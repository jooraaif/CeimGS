/*
 CeimGS - Swinging rope dispatch

 Coordinate native rope updates and associated services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_swinging_rope_scheduler.h"

static uint16_t adc16(uint16_t a, uint16_t b, uint16_t carryIn,
                      uint16_t *carryOut)
{
    uint32_t sum = (uint32_t)a + (uint32_t)b + (uint32_t)(carryIn & 1u);
    if (carryOut != 0)
        *carryOut = (uint16_t)((sum >> 16) & 1u);
    return (uint16_t)sum;
}

static uint16_t sbc16(uint16_t a, uint16_t b, uint16_t carryIn,
                      uint16_t *carryOut)
{
    uint32_t rhs = (uint32_t)b + (uint32_t)((carryIn & 1u) ? 0u : 1u);
    if (carryOut != 0)
        *carryOut = (uint16_t)(((uint32_t)a >= rhs) ? 1u : 0u);
    return (uint16_t)((uint32_t)a - rhs);
}

RastanRopePhaseProjection Rastan_RopeProjectPhase(
    uint16_t phase,
    RastanRopeReadWord24Fn readWord24,
    void *readUser)
{
    RastanRopePhaseProjection p = {0};
    uint16_t delta;

    /* The high byte selects a sampled rope profile. The low byte lets
     * phase accumulate between profile changes without rounding away
     * the original swing rate on every update. */
    p.selectorEven = (uint16_t)(((phase >> 8) & 0x00FFu) << 1);
    if (readWord24 != 0)
    {
        p.profileBase = readWord24(
            RAST_ROPE_PROFILE_BASE_TABLE + p.selectorEven, readUser);
        p.profileNext = readWord24(
            RAST_ROPE_PROFILE_BASE_TABLE + p.selectorEven + 2u, readUser);
    }

    /* $7760: SEC / SBC next-base pair, then one logical LSR. */
    delta = (uint16_t)(p.profileNext - p.profileBase);
    p.verticalSpan = (uint16_t)(delta >> 1);
    return p;
}

void Rastan_RopeAdvancePhase(RastanDcbView *rope)
{
    uint16_t carry;
    uint16_t phase;

    if (rope == 0)
        return;

    /* STEP1 is the phase accumulator and ACTION1 encodes its direction.
     * At each end, reflect by undoing two increments rather than simply
     * clamping to the limit; the overshoot is part of the next phase. */
    if ((int16_t)rope->action1 >= 0)
    {
        phase = adc16(rope->step1, rope->xtra1, 0u, 0);
        rope->step1 = phase;
        if (phase >= RAST_ROPE_PHASE_MAX)
        {
            /* CMP leaves C=1; first SBC consumes it, then explicit SEC. */
            phase = sbc16(phase, rope->xtra1, 1u, 0);
            phase = sbc16(phase, rope->xtra1, 1u, 0);
            rope->step1 = phase;
            rope->action1 = (uint16_t)(rope->action1 - 1u);
        }
    }
    else
    {
        phase = sbc16(rope->step1, rope->xtra1, 1u, &carry);
        rope->step1 = phase;
        if (carry == 0u)
        {
            /* First ADC intentionally consumes C=0 from the underflowing SBC. */
            phase = adc16(phase, rope->xtra1, 0u, 0);
            phase=adc16(phase,rope->xtra1,0u,0); /* explicit CLC before second */
            rope->step1 = phase;
            rope->action1 = (uint16_t)(rope->action1 + 1u);
        }
    }
}

static uint16_t rope_profile_x(
    const RastanDcbView *rope,
    uint16_t selectorEven,
    uint16_t targetY,
    RastanRopeReadWord24Fn readWord24,
    void *readUser)
{
    uint16_t a;
    uint16_t carry;
    uint16_t base;
    uint16_t index;
    uint16_t sample;

    /* $7814/$786D: SEC; SBC #$18; SBC ropeY; ASL; ADC $03:9C87,X. */
    a = sbc16(targetY, 0x0018u, 1u, &carry);
    a = sbc16(a, (uint16_t)rope->y, carry, &carry);
    carry = (uint16_t)((a >> 15) & 1u);
    a = (uint16_t)(a << 1);

    base = readWord24(
        RAST_ROPE_PROFILE_BASE_TABLE + selectorEven, readUser);
    index = adc16(a, base, carry, 0);

    /* M=16 load followed by AND #$00FF: only the low byte is retained. */
    sample = (uint16_t)(readWord24(
        RAST_ROPE_PROFILE_DATA_BASE + index, readUser) & 0x00FFu);
    return adc16(sample, (uint16_t)rope->x, 0u, 0);
}

static RastanSwingingRopeScheduledResult detach_or_finish(
    RastanDcbView *rope,
    RastanSwingingRopeSchedulerContext *ctx,
    int detached)
{
    if ((int16_t)rope->xtra2 >= 0)
    {
        rope->xtra2 = Rastan_RopeMakeDetachStamp(ctx->currentFrame);
        detached = 1;
    }
    return detached ? RAST_ROPE_SCHEDULED_DETACHED
                    : RAST_ROPE_SCHEDULED_UPDATED;
}

RastanSwingingRopeScheduledResult Rastan_SwingingRopeScheduledStep(
    RastanDcbIndex dcb,
    RastanSwingingRopeSchedulerContext *ctx)
{
    RastanDcbView rope;
    RastanDcbView player;
    RastanRopePhaseProjection oldProj;
    RastanRopePhaseProjection newProj;
    uint16_t targetY;
    uint16_t probeY;
    uint16_t endpointY;
    uint16_t remaining;
    uint16_t candidateX;
    uint16_t lowerX;
    uint16_t upperX;
    uint16_t selector;
    uint16_t carry;
    RastanSwingingRopeScheduledResult result = RAST_ROPE_SCHEDULED_UPDATED;

    if (ctx == 0 || ctx->readWord24 == 0
       || ctx->callRenderer == 0
       || ctx->playerDeltaX == 0 || ctx->playerDeltaY == 0)
        return RAST_ROPE_SCHEDULED_UNSUPPORTED;

    rope = Rastan_DcbRead(dcb);
    if (rope.type != RAST_SWINGING_ROPE_TYPE)
        return RAST_ROPE_SCHEDULED_UNSUPPORTED;

    player = Rastan_DcbRead(0u);

    /* $773B-$7751: render uses the OLD phase before the swing is advanced. */
    oldProj = Rastan_RopeProjectPhase(rope.step1, ctx->readWord24, ctx->readUser);
    /* Pass312: Pass147 owns the commercial $03:9A69 renderer.
     * Historical callRawService is ABI/history only and is never selected. */
    ctx->callRenderer(
        oldProj.selectorEven,
        (uint16_t)((uint16_t)rope.x - ctx->cameraX),
        (uint16_t)((uint16_t)rope.y - ctx->cameraY),
        ctx->rendererUser);

    Rastan_RopeAdvancePhase(&rope);
    newProj = Rastan_RopeProjectPhase(rope.step1, ctx->readWord24, ctx->readUser);
    selector = newProj.selectorEven;

    endpointY = adc16((uint16_t)rope.y, newProj.verticalSpan, 0u, 0);
    targetY = (uint16_t)player.y;

    /* Already attached: pre-adjust the tested player Y by the rope span delta. */
    if (player.action1 == RAST_ROPE_PLAYER_ACTION_SWINGING &&
       (int16_t)rope.xtra2 >= 0) {
        uint16_t delta = sbc16(newProj.verticalSpan, oldProj.verticalSpan, 1u, 0);
        targetY = adc16(delta, (uint16_t)player.y, 0u, 0);
    }

    /* $77EA-$77F9: wrapped unsigned vertical gate. */
    probeY = sbc16(targetY, 0x0018u, 1u, 0);
    if (probeY < (uint16_t)rope.y || probeY >= endpointY)
    {
        result = detach_or_finish(&rope, ctx, 0);
        Rastan_DcbWrite(dcb, &rope);
        return result;
    }

    remaining = sbc16(endpointY, targetY, 1u, 0);

    /* Player horizontal window is [X-8, X+8]. */
    lowerX = sbc16((uint16_t)player.x, 0x0008u, 1u, 0);
    upperX = adc16(lowerX, 0x0011u, 0u, 0);
    candidateX = rope_profile_x(&rope, selector, targetY,
                              ctx->readWord24, ctx->readUser);
    if (candidateX < lowerX || candidateX >= upperX)
    {
        result = detach_or_finish(&rope, ctx, 0);
        Rastan_DcbWrite(dcb, &rope);
        return result;
    }

    if ((int16_t)rope.xtra2 >= 0)
    {
        /* A positive XTRA2 is a live attachment distance. */
        if (player.action1 != RAST_ROPE_PLAYER_ACTION_SWINGING)
        {
            result = detach_or_finish(&rope, ctx, 1);
            Rastan_DcbWrite(dcb, &rope);
            return result;
        }

        targetY = sbc16(endpointY, rope.xtra2, 1u, 0);
        targetY = adc16(targetY, 0x0018u, 0u, 0);
        candidateX = rope_profile_x(&rope, selector, targetY,
                                  ctx->readWord24, ctx->readUser);

        /* Publish the displacement through the player-contact mailbox.
         * The player controller applies this correction in its own update;
         * the rope does not directly replace slot zero's world position. */
        *ctx->playerDeltaX = sbc16(candidateX, (uint16_t)player.x, 1u, 0);
        *ctx->playerDeltaY = sbc16(targetY, (uint16_t)player.y, 1u, 0);
        result = RAST_ROPE_SCHEDULED_FOLLOWING;
        Rastan_DcbWrite(dcb, &rope);
        return result;
    }

    /* Negative XTRA2 is a detach stamp / initial sentinel. */
    if (!Rastan_RopeRegrabLockoutExpired(ctx->currentFrame, rope.xtra2))
    {
        Rastan_DcbWrite(dcb, &rope);
        return RAST_ROPE_SCHEDULED_LOCKED_OUT;
    }

    rope.xtra2 = adc16(remaining, 0x0018u, 0u, 0);

    /* Shipping deliberately executes CLC before SBC here: targetY is one
       lower than ordinary endpointY-remaining arithmetic. */
    targetY = sbc16(endpointY, remaining, 0u, &carry);
    (void)carry;

    /* Raw machine gate is 8 <= Action1 < 17. Known valid states are even. */
    if (player.action1 < 0x0008u || player.action1 >= 0x0011u)
    {
        Rastan_DcbWrite(dcb, &rope);
        return RAST_ROPE_SCHEDULED_UPDATED;
    }

    {
        RastanRopePlayerControl control;
        control.action1 = player.action1;
        control.action2 = player.action2;
        control.step1 = player.step1;
        Rastan_RopeEnterPlayerSwingState(&control);
        player.action1 = control.action1;
        player.action2 = control.action2;
        player.step1 = control.step1;
    }
    Rastan_DcbWrite(0u, &player);

    *ctx->playerDeltaX = sbc16(candidateX, (uint16_t)player.x, 1u, 0);
    *ctx->playerDeltaY = sbc16(targetY, (uint16_t)player.y, 1u, 0);

    Rastan_DcbWrite(dcb, &rope);
    return RAST_ROPE_SCHEDULED_ATTACHED;
}
