/*
 CeimGS - Pursuit flyer dispatch

 Coordinate native Winged Man and Harpie action, attack and drawing services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_pursuit_flyer_scheduler.h"

#include <string.h>
#include <stdint.h>

/* Seven attack poses, but only the middle three carry an active secondary
 * rectangle. The facing-specific sentinel entries preserve wind-up and
 * recovery without treating every visible attack pose as damaging. */
const RastanCollisionSecondaryRecord
    g_rastanPursuitFlyerAttackHitbox[2][RAST_PURSUIT_ATTACK_STEPS] = {
    {
        { INT16_MIN, -1, -1, -1, -1, -1 },
        { INT16_MIN, -1, -1, -1, -1, -1 },
        { -17, -8, 0, 20, -15, 15 },
        { -17, -8, 0, 20, -15, 15 },
        { -17, -8, 0, 20, -15, 15 },
        { INT16_MIN, -1, -1, -1, -1, -1 },
        { INT16_MIN, -1, -1, -1, -1, -1 }
    },
    {
        { INT16_MIN, -1, -1, -1, -1, -1 },
        { INT16_MIN, -1, -1, -1, -1, -1 },
        { 8, 17, 0, 20, 15, 15 },
        { 8, 17, 0, 20, 15, 15 },
        { 8, 17, 0, 20, 15, 15 },
        { INT16_MIN, -1, -1, -1, -1, -1 },
        { INT16_MIN, -1, -1, -1, -1, -1 }
    }
};

const uint16_t
    g_rastanPursuitFlyerAttackSelectors[RAST_PURSUIT_ATTACK_STEPS] = {
        2, 4, 6, 6, 6, 4, 2
    };

static void set_direction_to_player(RastanDcbView *flyer, int16_t playerX)
{
    if ((uint16_t)playerX >= (uint16_t)flyer->x)
    {
        flyer->xtra1 = 2u;
        flyer->face = 0x8000u;
    }
    else
    {
        flyer->xtra1 = (uint16_t)(int16_t)-2;
        flyer->face = 0u;
    }
}

static uint16_t absolute_delta_x(int16_t playerX, int16_t flyerX)
{
    uint16_t delta = (uint16_t)((uint16_t)playerX - (uint16_t)flyerX);

    /* Shipping uses BPL and EOR #$FFFF / INC on the wrapped 16-bit result. */
    if ((delta & 0x8000u) != 0u)
        delta = (uint16_t)(~delta + 1u);
    return delta;
}

RastanPursuitFlyerRenderWork Rastan_PursuitFlyerBuildRenderWork(
    const RastanDcbView *flyer)
{
    RastanPursuitFlyerRenderWork work;
    int16_t xoff;

    memset(&work, 0, sizeof(work));
    if (flyer == 0)
        return work;

    /* $BCEA/$C1E0: signed XTRA1 selects X-8 or X+8. */
    xoff = ((int16_t)flyer->xtra1 < 0) ? -8 : 8;
    work.originX = (int16_t)(flyer->x + xoff);
    work.originY = flyer->y;
    work.face = flyer->face;
    work.left = -15;
    work.right = 16;
    work.top = -2;
    work.bottom = 3;
    return work;
}

RastanCollisionBodyRecord Rastan_PursuitFlyerBuildCollisionBody(
    const RastanDcbView *flyer)
{
    RastanCollisionBodyRecord body = {
        0, 0,
        -3, 3,
        -16, 0,
        12, 4
    };

    if (flyer != 0)
    {
        body.originX = (uint16_t)flyer->x;
        body.originY = (uint16_t)flyer->y;
    }
    return body;
}

void Rastan_PursuitFlyerFineRetarget(
    RastanDcbView *flyer,
    int16_t playerX,
    uint16_t rngWord)
{
    uint16_t player = (uint16_t)playerX;
    uint16_t actor;
    uint16_t delta;

    if (flyer == 0)
        return;

    actor = (uint16_t)flyer->x;
    delta = (uint16_t)(player - actor);

    /*
     * Shipping $A276 facing pre-pass:
     *   negative delta in [-48,-1] -> FACE=0
     *   non-negative delta in [0,47] -> FACE=$8000
     *   otherwise FACE follows signed XTRA1.
     */
    if (player < actor)
    {
        if (delta >= 0xFFD0u)
            flyer->face = 0u;
        else
            flyer->face = ((int16_t)flyer->xtra1 >= 0) ? 0x8000u : 0u;
    }
    else
    {
        if (delta < 0x0030u)
            flyer->face = 0x8000u;
        else
            flyer->face = ((int16_t)flyer->xtra1 >= 0) ? 0x8000u : 0u;
    }

    /* $D107; AND #$003F. Zero is the exact 1/64 retarget event. */
    if ((rngWord & 0x003Fu) == 0u)
        set_direction_to_player(flyer, playerX);
}

static bool apply_collision(
    RastanDcbIndex dcb,
    RastanDcbView *flyer,
    RastanPursuitCollisionPhase phase,
    const RastanCollisionSecondaryRecord *secondary,
    RastanCollisionInput *input,
    RastanPursuitFlyerSchedulerContext *ctx)
{
    RastanCollisionBodyRecord body;
    RastanCollisionActions actions;
    RastanPursuitHitOutcome hit;
    uint16_t resultWord;

    body = Rastan_PursuitFlyerBuildCollisionBody(flyer);
    input->targetType = flyer->type;
    input->targetTimer = flyer->timer;

    resultWord = Rastan_EvaluateCollision(
        &body, secondary, input, &actions);

    Rastan_CollisionImportTargetWrites(dcb, flyer, &actions);

    if (ctx->consumeCollisionResult != 0)
    {
        ctx->consumeCollisionResult(
            dcb, flyer, phase, resultWord, &actions,
            ctx->collisionResultUser);
    }

    hit = Rastan_PursuitFlyerApplyDamage(flyer, resultWord);
    if (hit != RAST_PURSUIT_HIT_KILLED)
        return false;

    /* Native movement and LIFE subtraction precede $3498. The notice
     * and destruction wave must observe that live pose and health. */
    Rastan_DcbWrite(dcb, flyer);
    if (ctx->awardScore != 0)
    {
        ctx->awardScore(
            dcb, Rastan_PursuitFlyerKillScoreUnits(), ctx->scoreUser);
    }
    if (ctx->destroy != 0)
        ctx->destroy(dcb, flyer, ctx->destroyUser);
    return true;
}

static const RastanCollisionSecondaryRecord *attack_secondary(
    const RastanDcbView *flyer)
{
    uint16_t bank = ((int16_t)flyer->face < 0) ? 1u : 0u;
    uint16_t step = flyer->step2;

    if (step >= RAST_PURSUIT_ATTACK_STEPS)
        step = RAST_PURSUIT_ATTACK_STEPS - 1u;
    return &g_rastanPursuitFlyerAttackHitbox[bank][step];
}

static bool advance_action2(
    RastanDcbIndex dcb,
    RastanDcbView *flyer,
    int16_t playerX,
    RastanCollisionInput *input,
    RastanPursuitFlyerSchedulerContext *ctx,
    uint16_t *attackSelector,
    bool *killed)
{
    uint16_t absX;
    uint16_t oldStep;

    *attackSelector = 0u;
    *killed = false;

    /* Horizontal proximity chooses between reorientation/fast pursuit and
     * an attack. ACT2 can change the next ACT1 motion without executing
     * another movement step in this update. */
    if (flyer->action2 == RAST_PURSUIT_FLYER_ACTION2_PROXIMITY)
    {
        absX = absolute_delta_x(playerX, flyer->x);
        if (absX >= RAST_PURSUIT_REORIENT_RANGE)
            return true;

        if (absX >= RAST_PURSUIT_ATTACK_RANGE)
        {
            if (flyer->action1 != RAST_FLYING_FAST_PURSUIT)
            {
                set_direction_to_player(flyer, playerX);
                flyer->action1 = RAST_FLYING_FAST_PURSUIT;
                flyer->xtra2 = 0u;
            }
            return true;
        }

        if (ctx->allowAttack != 0 && !ctx->allowAttack(dcb, flyer, ctx->attackUser))
            return true;

        /*
         * Shipping increments Action2 twice and enters the attack body in the
         * same update with STEP2=0.
         */
        flyer->action2 = RAST_PURSUIT_FLYER_ACTION2_ATTACK;
        flyer->step2 = 0u;
    }
    else if (flyer->action2 != RAST_PURSUIT_FLYER_ACTION2_ATTACK)
    {
        return false;
    }

    if (flyer->step2 == RAST_PURSUIT_ATTACK_STEPS)
    {
        flyer->step2 = 0u;
        flyer->action2 = RAST_PURSUIT_FLYER_ACTION2_PROXIMITY;
        flyer->action1 = RAST_FLYING_FINE_PURSUIT;
        flyer->step1 = 0u;
        return true;
    }

    oldStep = flyer->step2;
    /* $B9A1/$BED5 are new $3FC1 calls: the native service re-reads
     * slot-zero ACT1 and geometry. A fatal primary hit can close the
     * entry gate before this query. Do not retain the earlier input. */
    memset(input, 0, sizeof(*input));
    /* Context coordinates are only a default for historical providers.
     * A live provider owns the actual $9AD8 body-origin lanes. */
    input->playerX = (uint16_t)ctx->playerX;
    input->playerY = (uint16_t)ctx->playerY;
    ctx->prepareCollisionInput(dcb, flyer, input, ctx->collisionInputUser);
    if (apply_collision(
            dcb, flyer, RAST_PURSUIT_COLLISION_ATTACK,
            attack_secondary(flyer), input, ctx)) {
        /* $B9D8 -> $B9A9 / $BF0E -> $BEDF continue through
         * INC STEP2 and the ordinary compositor after $39E9. Do not
         * overwrite the converted slot with the pre-conversion view. */
        RastanDcbView effect = Rastan_DcbRead(dcb);
        flyer->step2 = (uint16_t)(oldStep + 1u);
        effect.step2 = flyer->step2;
        Rastan_DcbWrite(dcb, &effect);
        *attackSelector = g_rastanPursuitFlyerAttackSelectors[oldStep];
        *killed = true;
        return true;
    }

    flyer->step2 = (uint16_t)(oldStep + 1u);
    *attackSelector = g_rastanPursuitFlyerAttackSelectors[oldStep];
    return true;
}

RastanPursuitScheduledResult Rastan_PursuitFlyerScheduledStep(
    RastanDcbIndex dcb,
    RastanPursuitFlyerKind kind,
    RastanPursuitFlyerSchedulerContext *ctx)
{
    RastanDcbView flyer;
    RastanPursuitFlyerRenderWork renderWork;
    RastanCollisionInput input;
    uint16_t flightSelector;
    uint16_t attackSelector;
    uint16_t rngWord = 0u;
    bool killed;
    bool fastEntry;

    if (ctx == 0 || ctx->prepareCollisionInput == 0)
        return RAST_PURSUIT_SCHEDULED_UNSUPPORTED;

    flyer = Rastan_DcbRead(dcb);
    if ((kind == RAST_PURSUIT_FLYER_WINGED_MAN
            && flyer.type != RAST_WINGED_MAN_TYPE)
        || (kind == RAST_PURSUIT_FLYER_BAT
            && flyer.type != RAST_BAT_TYPE))
        return RAST_PURSUIT_SCHEDULED_UNSUPPORTED;

    if (flyer.action1 != RAST_FLYING_FAST_PURSUIT
        && flyer.action1 != RAST_FLYING_FINE_PURSUIT)
        return RAST_PURSUIT_SCHEDULED_UNSUPPORTED;
    if (flyer.action2 != RAST_PURSUIT_FLYER_ACTION2_PROXIMITY
        && flyer.action2 != RAST_PURSUIT_FLYER_ACTION2_ATTACK)
        return RAST_PURSUIT_SCHEDULED_UNSUPPORTED;

    /* Fine pursuit always consumes exactly one $D107 word after primary hit. */
    if (flyer.action1 == RAST_FLYING_FINE_PURSUIT && ctx->rng == 0)
        return RAST_PURSUIT_SCHEDULED_UNSUPPORTED;

    /* $BCEA/$C1E0 is called before the Action1 movement. */
    renderWork = Rastan_PursuitFlyerBuildRenderWork(&flyer);

    /* Remember which motion handler actually ran. A terminal fast step
     * may publish fine pursuit for the next update, but must not also
     * consume the fine-path random word in the current update. */
    fastEntry = flyer.action1 == RAST_FLYING_FAST_PURSUIT;
    if (fastEntry)
        Rastan_PursuitFlyerAdvanceFastMotion(&flyer, ctx->playerY);
    else
        Rastan_PursuitFlyerAdvanceFine(&flyer, ctx->playerY);

    memset(&input, 0, sizeof(input));
    input.playerX = (uint16_t)ctx->playerX;
    input.playerY = (uint16_t)ctx->playerY;
    ctx->prepareCollisionInput(
        dcb, &flyer, &input, ctx->collisionInputUser);

    /* Primary $BD1D/$C213 collision occurs after movement, before animation. */
    if (apply_collision(
            dcb, &flyer, RAST_PURSUIT_COLLISION_PRIMARY,
            &g_rastanDisabledSecondaryCollision, &input, ctx)) {
        return RAST_PURSUIT_SCHEDULED_KILLED;
    }

    if (fastEntry)
    {
        /* Fast terminal frame never enters the fine retarget helper. */
        Rastan_PursuitFlyerAdvanceFastCounter(&flyer);
    }
    else
    {
        rngWord = ctx->rng(ctx->rngUser);
        Rastan_PursuitFlyerFineRetarget(&flyer, ctx->playerX, rngWord);
    }

    flightSelector = Rastan_PursuitFlyerAdvanceAnimation(&flyer, kind);

    if (!advance_action2(
            dcb, &flyer, ctx->playerX, &input, ctx,
            &attackSelector, &killed)) {
        return RAST_PURSUIT_SCHEDULED_UNSUPPORTED;
    }
    if (ctx->submitRender != 0)
    {
        ctx->submitRender(
            dcb, kind, &renderWork,
            flightSelector, attackSelector, &flyer, ctx->renderUser);
    }

    if (killed)
        return RAST_PURSUIT_SCHEDULED_KILLED;

    Rastan_DcbWrite(dcb, &flyer);
    return RAST_PURSUIT_SCHEDULED_UPDATED;
}
