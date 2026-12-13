/*
 CeimGS - Chimera dispatch

 Coordinate the native action sequence and associated services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_chimera_scheduler.h"
#include "rastan_resident_range.h"

#include <string.h>

static const RastanShapeId kRiseBody[5] = {
    0x0605,0x0605,0x0605,0x0603,0x0603
};
static const int16_t kRisePart[5] = {
    -1,-1,-1,0x060B,0x060C
};
static const RastanShapeId kFallBody[6] = {
    0x0603,0x0606,0x0606,0x0606,0x0604,0x0604
};
static const int16_t kFallPart[6] = {
    0x060B,-1,-1,-1,0x060B,0x060B
};

enum
{
    RAST_CHIMERA_COMMON_GROUND_PART = 0x060A,
    RAST_CHIMERA_STEP_PART          = 0x060B,
    RAST_CHIMERA_STEP_BODY          = 0x0605,
    RAST_CHIMERA_FALL_BODY          = 0x0606,
    RAST_CHIMERA_RAW_SPAWN_A        = 0x10E6,
    RAST_CHIMERA_RAW_SPAWN_X        = 0xFFFF,
    RAST_CHIMERA_RAW_SPAWN_Y        = 0xFF02
};

static uint16_t next_rng(RastanChimeraSchedulerContext *ctx)
{
    return (ctx != 0 && ctx->rng != 0) ? ctx->rng(ctx->rngUser) : 0u;
}

static void submit_parent_shape(
    RastanDcbIndex dcb,
    const RastanDcbView *c,
    RastanShapeId shape,
    RastanChimeraSchedulerContext *ctx)
{
    if (ctx->submitShape != 0 && shape != 0u)
    {
        ctx->submitShape(
            dcb,
            (RastanShapeId)(shape | c->face),
            c->x,
            c->y,
            ctx->shapeUser);
    }
}

static void submit_parent_pair(
    RastanDcbIndex dcb,
    const RastanDcbView *c,
    int16_t first,
    RastanShapeId body,
    RastanChimeraSchedulerContext *ctx)
{
    if (first >= 0)
        submit_parent_shape(dcb, c, (RastanShapeId)first, ctx);
    submit_parent_shape(dcb, c, body, ctx);
}

static void set_direction_toward_player(
    RastanDcbView *c,
    const RastanChimeraSchedulerContext *ctx)
{
    if ((uint16_t)ctx->playerX >= (uint16_t)c->x)
    {
        c->xtra1 = 1u;
        c->face = RAST_CHIMERA_FACE_POSITIVE;
    }
    else
    {
        c->xtra1 = 0xFFFFu;
        c->face = RAST_CHIMERA_FACE_NEGATIVE;
    }
}

/* Exact ground-only helper $ADDA. */
static void update_ground_direction(
    RastanDcbView *c,
    RastanChimeraSchedulerContext *ctx)
{
    int32_t dx = (int32_t)(uint16_t)ctx->playerX - (uint16_t)c->x;

    if (dx >= -48 && dx < 48)
        c->face = (dx >= 0)
            ? RAST_CHIMERA_FACE_POSITIVE
            : RAST_CHIMERA_FACE_NEGATIVE;
    else
        Rastan_ChimeraSyncFace(c);

    /* $AE06 JSR $D107 / AND #$003F. */
    if ((next_rng(ctx) & 0x003Fu) == 0u)
        set_direction_toward_player(c, ctx);
}

static bool prepare_collision(
    RastanDcbIndex dcb,
    const RastanDcbView *actor,
    RastanChimeraSchedulerContext *ctx,
    RastanCollisionInput *input)
{
    if (ctx->collisionSharedState != 0)
    {
        if (!Rastan_BuildCollisionInput(ctx->collisionSharedState, input))
            return false;
    }
    else
    {
        memset(input, 0, sizeof(*input));
        if (ctx->prepareCollisionInput == 0
            || !ctx->prepareCollisionInput(dcb, actor, input, ctx->collisionInputUser))
            return false;
    }
    input->fireSwordSnapshotState = ctx->fireSwordSnapshotState;
    return true;
}

static RastanChimeraScheduledResult body_collision(
    RastanDcbIndex dcb,
    RastanDcbView *c,
    RastanChimeraSchedulerContext *ctx)
{
    RastanCollisionInput in;
    RastanChimeraCollisionOutcome out;

    /* $AD7E nearby/offscreen gate. */
    if (Rastan_UnsignedCoordinateDistance(ctx->playerX, c->x) >= 0x0100u
        || Rastan_UnsignedCoordinateDistance(ctx->playerY, c->y) >= 0x0140u) {
        if (ctx->offscreen != 0)
            ctx->offscreen(dcb, ctx->offscreenUser);
        return RAST_CHIMERA_SCHEDULED_OFFSCREEN;
    }

    if (!prepare_collision(dcb, c, ctx, &in))
        return RAST_CHIMERA_SCHEDULED_UPDATED;

    out = Rastan_ChimeraEvaluateBodyCollision(c, &in);
    Rastan_CollisionImportTargetWrites(dcb, c, &out.actions);

    if (ctx->consumeCollisionResult != 0)
    {
        ctx->consumeCollisionResult(
            dcb, c, out.resultWord, &out.actions, ctx->collisionResultUser);
    }

    if (out.killed)
    {
        /* $3498 reads the live DCB, not the scheduler's entry pose. */
        Rastan_DcbWrite(dcb, c);
        if (ctx->killed != 0)
            ctx->killed(dcb, out.scoreUnits, ctx->killedUser);
        return RAST_CHIMERA_SCHEDULED_KILLED;
    }

    return RAST_CHIMERA_SCHEDULED_UPDATED;
}

static RastanDcbIndex construct_fireball(
    const RastanDcbView *parent,
    const RastanChimeraFireballSpawn *spawn)
{
    RastanDcbIndex child;
    RastanDcbView f;

    child = Rastan_DcbAlloc(
        RAST_CHIMERA_FIREBALL_TYPE,
        (int16_t)(parent->x + spawn->xOffset),
        (int16_t)(parent->y + spawn->yOffset));

    if (child == RASTAN_DCB_INVALID_INDEX)
        return child;

    f = Rastan_DcbRead(child);
    f.life = 48u; /* shipping $2BB1 initializer, not proven HP */
    f.action1 = spawn->childAction1;
    f.step1 = 0u;
    Rastan_DcbWrite(child, &f);
    return child;
}

static bool try_begin_attack(
    RastanDcbView *c,
    RastanChimeraSchedulerContext *ctx,
    RastanChimeraFrame *frame)
{
    uint16_t r;

    if (c->action2 != 0u)
        return false;
    if (Rastan_ModularAttackDistance(ctx->playerX, c->x) >= 64u)
        return false;
    if (Rastan_ModularAttackDistance(ctx->playerY, c->y) >= 256u)
        return false;

    /* Shipping consumes this RNG only after both distance gates pass. */
    r = next_rng(ctx);
    if (ctx->allowAttack && !ctx->allowAttack(ctx->attackUser))
        return false;
    return Rastan_ChimeraTryBeginAttack(
        c, ctx->playerX, ctx->playerY, r, frame);
}

static bool advance_attack_layer(
    RastanDcbIndex dcb,
    RastanDcbView *c,
    RastanChimeraSchedulerContext *ctx,
    RastanChimeraFrame *frame)
{
    uint16_t variant = 0u;

    memset(frame, 0, sizeof(*frame));

    if (c->action2 == 0u)
        return try_begin_attack(c, ctx, frame);

    if (c->step2 == RAST_CHIMERA_FIRE_STEP)
        variant = (uint16_t)(next_rng(ctx) & 4u);

    *frame = Rastan_ChimeraAdvanceAttack(c, variant);

    if (frame->spawnFireball)
    {
        RastanDcbIndex child = construct_fireball(c, &frame->fireball);

        if (ctx->fireballSpawned != 0 && child != RASTAN_DCB_INVALID_INDEX)
        {
            ctx->fireballSpawned(
                dcb, child, &frame->fireball, ctx->fireballSpawnedUser);
        }

        (void)Rastan_AudioSubmitSampled(
            ctx->audioServices, dcb,
            RAST_CHIMERA_RAW_SPAWN_A,
            RAST_CHIMERA_RAW_SPAWN_X,
            RAST_CHIMERA_RAW_SPAWN_Y);
    }

    return true;
}

static void render_attack_or_ground(
    RastanDcbIndex dcb,
    RastanDcbView *c,
    RastanShapeId groundShape,
    bool groundEntry,
    RastanChimeraSchedulerContext *ctx)
{
    RastanChimeraFrame attack;
    bool active = advance_attack_layer(dcb, c, ctx, &attack);

    if (active)
    {
        if (attack.attackEnded)
        {
            submit_parent_pair(
                dcb, c, RAST_CHIMERA_COMMON_GROUND_PART,
                attack.primaryShape, ctx);
        }
        else
        {
            submit_parent_shape(dcb, c, attack.primaryShape, ctx);
        }
        return;
    }

    if (groundEntry)
    {
        submit_parent_pair(
            dcb, c, RAST_CHIMERA_COMMON_GROUND_PART,
            groundShape, ctx);
    }
    else
    {
        /* Defensive reproduction of action-$00/no-attack fallthrough. */
        submit_parent_shape(
            dcb, c, RAST_CHIMERA_COMMON_GROUND_PART, ctx);
    }
}

RastanChimeraScheduledResult Rastan_ChimeraScheduledStep(
    RastanDcbIndex dcb,
    RastanChimeraSchedulerContext *ctx)
{
    RastanDcbView c;
    unsigned guard = 0u;

    if (ctx == 0)
        return RAST_CHIMERA_SCHEDULED_UNSUPPORTED;

    c = Rastan_DcbRead(dcb);
    if (c.type != RAST_CHIMERA_TYPE)
        return RAST_CHIMERA_SCHEDULED_UNSUPPORTED;

    while (++guard <= 24u)
    {
        RastanChimeraScheduledResult cr;

        switch (c.action1)
        {
        case RAST_CHIMERA_FIREBALL_ATTACK:
            cr = body_collision(dcb, &c, ctx);
            if (cr != RAST_CHIMERA_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(dcb, &c);
                return cr;
            }
            render_attack_or_ground(dcb, &c, 0u, false, ctx);
            Rastan_DcbWrite(dcb, &c);
            return RAST_CHIMERA_SCHEDULED_UPDATED;

        case RAST_CHIMERA_GROUND_MOVE: {
            RastanGroundClassResult g;
            RastanShapeId groundShape;

            if (ctx->terrainOps == 0)
                return RAST_CHIMERA_SCHEDULED_UNSUPPORTED;

            g = Rastan_ResidentGroundClassify(&c, ctx->terrainOps);

            switch (g.a)
            {
            case RAST_GROUND_REVERSE:
                c.xtra1 = (uint16_t)(-(int16_t)c.xtra1);
                Rastan_ChimeraSyncFace(&c);
                break;

            case RAST_GROUND_ADVANCE:
                c.x = (int16_t)(c.x + (int16_t)c.xtra1);
                break;

            case RAST_GROUND_STEP_UP:
                c.action1 = RAST_CHIMERA_STEP_UP;
                c.step1 = 0u;
                c.step2 = g.y;
                Rastan_ChimeraAdvanceStepUp(&c); /* movement before $AD7E */
                cr = body_collision(dcb, &c, ctx);
                if (cr != RAST_CHIMERA_SCHEDULED_UPDATED)
                {
                    Rastan_DcbWrite(dcb, &c);
                    return cr;
                }
                submit_parent_pair(
                    dcb, &c, RAST_CHIMERA_STEP_PART,
                    RAST_CHIMERA_STEP_BODY, ctx);
                Rastan_DcbWrite(dcb, &c);
                return RAST_CHIMERA_SCHEDULED_UPDATED;

            case RAST_GROUND_LEDGE_DROP:
                c.action1 = RAST_CHIMERA_LEDGE_FALL_START;
                c.step1 = 0u;
                cr = body_collision(dcb, &c, ctx); /* before first fall-start move */
                if (cr != RAST_CHIMERA_SCHEDULED_UPDATED)
                {
                    Rastan_DcbWrite(dcb, &c);
                    return cr;
                }
                Rastan_ChimeraAdvanceLedgeStart(&c);
                submit_parent_pair(
                    dcb, &c, RAST_CHIMERA_COMMON_GROUND_PART,
                    RAST_CHIMERA_FALL_BODY, ctx);
                Rastan_DcbWrite(dcb, &c);
                return RAST_CHIMERA_SCHEDULED_UPDATED;

            case RAST_GROUND_LEAP:
            default:
                c.action1 = RAST_CHIMERA_LEAP_RISE;
                c.step1 = 0u;
                cr = body_collision(dcb, &c, ctx); /* before first rise move */
                if (cr != RAST_CHIMERA_SCHEDULED_UPDATED)
                {
                    Rastan_DcbWrite(dcb, &c);
                    return cr;
                }
                Rastan_ChimeraAdvanceLeapRise(&c);
                submit_parent_pair(dcb, &c, kRisePart[0], kRiseBody[0], ctx);
                Rastan_DcbWrite(dcb, &c);
                return RAST_CHIMERA_SCHEDULED_UPDATED;
            }

            /* Ground classes 0/1 converge through $A9A9. */
            cr = body_collision(dcb, &c, ctx);
            if (cr != RAST_CHIMERA_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(dcb, &c);
                return cr;
            }

            update_ground_direction(&c, ctx);
            groundShape = Rastan_ChimeraAdvanceGroundAnimation(&c);
            render_attack_or_ground(dcb, &c, groundShape, true, ctx);
            Rastan_DcbWrite(dcb, &c);
            return RAST_CHIMERA_SCHEDULED_UPDATED;
        }

        case RAST_CHIMERA_LEAP_RISE: {
            uint16_t old = c.step1;
            if (old >= 5u)
            {
                c.action1 = RAST_CHIMERA_LEAP_FALL;
                c.step1 = 0u;
                continue; /* shipping JMP $AA5B; collision before first fall move */
            }

            cr = body_collision(dcb, &c, ctx);
            if (cr != RAST_CHIMERA_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(dcb, &c);
                return cr;
            }
            Rastan_ChimeraAdvanceLeapRise(&c);
            submit_parent_pair(dcb, &c, kRisePart[old], kRiseBody[old], ctx);
            Rastan_DcbWrite(dcb, &c);
            return RAST_CHIMERA_SCHEDULED_UPDATED;
        }

        case RAST_CHIMERA_LEAP_FALL: {
            uint16_t old = c.step1;
            if (old >= 6u)
            {
                c.action1 = RAST_CHIMERA_GROUND_MOVE;
                c.step1 = 0u;
                continue; /* shipping JMP $A93E */
            }

            cr = body_collision(dcb, &c, ctx);
            if (cr != RAST_CHIMERA_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(dcb, &c);
                return cr;
            }
            Rastan_ChimeraAdvanceLeapFall(&c);
            submit_parent_pair(dcb, &c, kFallPart[old], kFallBody[old], ctx);
            Rastan_DcbWrite(dcb, &c);
            return RAST_CHIMERA_SCHEDULED_UPDATED;
        }

        case RAST_CHIMERA_LEDGE_FALL_START: {
            uint16_t old = c.step1;
            if (old >= 4u)
            {
                c.action1 = RAST_CHIMERA_LEDGE_FALL_CONTINUE;
                c.step1 = 0u;
                continue; /* shipping JMP $AB1B */
            }

            cr = body_collision(dcb, &c, ctx);
            if (cr != RAST_CHIMERA_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(dcb, &c);
                return cr;
            }
            Rastan_ChimeraAdvanceLedgeStart(&c);
            submit_parent_pair(
                dcb, &c, RAST_CHIMERA_COMMON_GROUND_PART,
                RAST_CHIMERA_FALL_BODY, ctx);
            Rastan_DcbWrite(dcb, &c);
            return RAST_CHIMERA_SCHEDULED_UPDATED;
        }

        case RAST_CHIMERA_LEDGE_FALL_CONTINUE: {
            RastanResidentLandingProbe landing;

            if (ctx->terrainMemory == 0)
                return RAST_CHIMERA_SCHEDULED_UNSUPPORTED;

            landing = Rastan_ResidentLanding368C(&c, ctx->terrainMemory);
            if (landing.terrain.carrySet)
            {
                Rastan_ChimeraAdvanceLedgeContinue(
                    &c, true, landing.rawDp0E);
                continue; /* landing tail-jumps to ground classifier */
            }

            cr = body_collision(dcb, &c, ctx);
            if (cr != RAST_CHIMERA_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(dcb, &c);
                return cr;
            }
            Rastan_ChimeraAdvanceLedgeContinue(
                &c, false, landing.rawDp0E);
            submit_parent_pair(
                dcb, &c, RAST_CHIMERA_COMMON_GROUND_PART,
                RAST_CHIMERA_FALL_BODY, ctx);
            Rastan_DcbWrite(dcb, &c);
            return RAST_CHIMERA_SCHEDULED_UPDATED;
        }

        case RAST_CHIMERA_STEP_UP: {
            Rastan_ChimeraAdvanceStepUp(&c);
            cr = body_collision(dcb, &c, ctx); /* $AB9C after movement */
            if (cr != RAST_CHIMERA_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(dcb, &c);
                return cr;
            }
            submit_parent_pair(
                dcb, &c, RAST_CHIMERA_STEP_PART,
                RAST_CHIMERA_STEP_BODY, ctx);
            Rastan_DcbWrite(dcb, &c);
            return RAST_CHIMERA_SCHEDULED_UPDATED;
        }

        case RAST_CHIMERA_STEP_SETTLE: {
            uint16_t old = c.step1;
            if (old >= 4u)
            {
                c.action1 = RAST_CHIMERA_GROUND_MOVE;
                c.step1 = 0u;
                continue; /* shipping JMP $A93E */
            }

            Rastan_ChimeraAdvanceStepSettle(&c);
            cr = body_collision(dcb, &c, ctx); /* after movement */
            if (cr != RAST_CHIMERA_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(dcb, &c);
                return cr;
            }
            submit_parent_pair(
                dcb, &c, RAST_CHIMERA_STEP_PART,
                RAST_CHIMERA_STEP_BODY, ctx);
            Rastan_DcbWrite(dcb, &c);
            return RAST_CHIMERA_SCHEDULED_UPDATED;
        }

        default:
            return RAST_CHIMERA_SCHEDULED_UNSUPPORTED;
        }
    }

    return RAST_CHIMERA_SCHEDULED_UNSUPPORTED;
}

static RastanTerrainProbeSetup fireball_probe(const RastanDcbView *f)
{
    RastanTerrainProbeSetup s = {0, 0, 0, 0, 0, 0};
    s.anchorX = f->x;
    s.anchorY = f->y;
    s.raw50 = -1;
    s.raw52 = +1;
    s.raw54 = -1;
    s.raw56 = +1;
    return s;
}

static RastanChimeraFireballScheduledResult fireball_to_impact(
    RastanDcbIndex dcb,
    RastanDcbView *f,
    RastanChimeraSchedulerContext *ctx)
{
    RastanImpactFrame impact;

    f->type = RAST_SHARED_IMPACT_TYPE;
    f->step1 = 0u;

    /* Shipping $AE85 JMP $B7BF: first $0069 frame is same-update. */
    impact = Rastan_ImpactAdvance(f);
    if (impact.firstFrameSetup)
    {
        if (ctx->viewEventServices != 0)
            (void)Rastan_DcbViewEventEmitImpact(dcb, f, ctx->viewEventServices);
        /* Pass315: legacy impactFirstFrame is ABI/history only. */
    }
    if (impact.draw && ctx->submitShape != 0)
        ctx->submitShape(dcb, impact.shape, f->x, f->y, ctx->shapeUser);

    Rastan_DcbWrite(dcb, f);
    return RAST_CHIMERA_FIREBALL_IMPACT;
}

RastanChimeraFireballScheduledResult
Rastan_ChimeraFireballScheduledStep(
    RastanDcbIndex dcb,
    RastanChimeraSchedulerContext *ctx)
{
    RastanDcbView f;
    RastanCollisionInput in;
    RastanChimeraFireballCollisionOutcome co;
    RastanTerrainProbeSetup probe;
    RastanFireballFrame frame;
    RastanDcbView player;
    bool blocked = false;
    bool groundContact = false;
    int16_t dx;

    if (ctx == 0)
        return RAST_CHIMERA_FIREBALL_UNSUPPORTED;

    f = Rastan_DcbRead(dcb);
    if (f.type != RAST_CHIMERA_FIREBALL_TYPE)
        return RAST_CHIMERA_FIREBALL_UNSUPPORTED;

    /* $AE2D calls $3FC1 before any terrain or movement work. */
    if (prepare_collision(dcb, &f, ctx, &in))
    {
        player = Rastan_DcbRead(0u);
        co = Rastan_ChimeraFireballEvaluateCollision(
            &f, player.xtra1, &in);

        Rastan_CollisionImportTargetWrites(dcb, &f, &co.actions);

        if (ctx->consumeCollisionResult != 0)
        {
            ctx->consumeCollisionResult(
                dcb, &f, co.resultWord, &co.actions, ctx->collisionResultUser);
        }

        if (co.convertToImpact)
            return fireball_to_impact(dcb, &f, ctx);
    }

    if (ctx->terrainMemory == 0)
        return RAST_CHIMERA_FIREBALL_UNSUPPORTED;

    probe = fireball_probe(&f);

    if (f.action1 == 0x08u)
    {
        RastanTerrain368CResult ground =
            Rastan_TerrainPrimitive368C(
                &probe, 0, +6, ctx->terrainMemory);
        groundContact = ground.carrySet;
    }
    else if (f.action1 <= 0x06u && (f.action1 & 1u) == 0u)
    {
        uint16_t clear = 1u;
        dx = Rastan_ChimeraFireballCurrentDeltaX(&f);

        if (dx != 0)
        {
            if (f.action1 == 0x00u || f.action1 == 0x04u)
            {
                clear = Rastan_TerrainPrimitive3750WithX(
                    &probe, 0, dx, ctx->terrainMemory);
            }
            else
            {
                clear = Rastan_TerrainPrimitive36F9WithX(
                    &probe, 0, dx, ctx->terrainMemory);
            }
        }

        blocked = (clear == 0u);
    }
    else
    {
        return RAST_CHIMERA_FIREBALL_UNSUPPORTED;
    }

    frame = Rastan_ChimeraFireballAdvance(&f, blocked, groundContact);
    if (frame.convertedToImpact)
        return fireball_to_impact(dcb, &f, ctx);

    if (ctx->submitShape != 0 && frame.shape != 0u)
        ctx->submitShape(dcb, frame.shape, f.x, f.y, ctx->shapeUser);

    Rastan_DcbWrite(dcb, &f);
    return RAST_CHIMERA_FIREBALL_UPDATED;
}
