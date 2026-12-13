/*
 CeimGS - Mantis dispatch

 Coordinate native actor updates and projectile release.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_many_armed_bug_scheduler.h"
#include "rastan_resident_range.h"
#include <string.h>

static uint16_t next_rng(RastanManyArmedBugSchedulerContext *ctx)
{
    return (ctx != 0 && ctx->rng != 0) ? ctx->rng(ctx->rngUser) : 0u;
}

static void set_direction_toward_player(
    RastanDcbView *bug, const RastanManyArmedBugSchedulerContext *ctx)
{
    if ((uint16_t)ctx->playerX >= (uint16_t)bug->x)
    {
        bug->xtra1 = 2u;
        bug->face = 0x8000u;
    }
    else
    {
        bug->xtra1 = (uint16_t)(int16_t)-2;
        bug->face = 0u;
    }
}

/* Exact post-ground helper chain $B65C / shared $A276. */
static void update_ground_direction(
    RastanDcbView *bug, RastanManyArmedBugSchedulerContext *ctx)
{
    int32_t dx = (int32_t)(uint16_t)ctx->playerX - (uint16_t)bug->x;
    uint16_t adx = (uint16_t)(dx < 0 ? -dx : dx);

    if (bug->action2 == 8u)
    {
        if (dx >= -48 && dx < 48)
            bug->face = (dx >= 0) ? 0x8000u : 0u;
        else
            bug->face = ((int16_t)bug->xtra1 < 0) ? 0u : 0x8000u;

        if (adx >= 160u)
        {
            bug->action2 = 0u;
            bug->xtra2 = 0u;
            set_direction_toward_player(bug, ctx);
            return;
        }

        if ((next_rng(ctx) & 0x001Fu) == 0u)
            set_direction_toward_player(bug, ctx);
        return;
    }

    if (dx >= -48 && dx < 48)
        bug->face = (dx >= 0) ? 0x8000u : 0u;
    else
        bug->face = ((int16_t)bug->xtra1 < 0) ? 0u : 0x8000u;

    if ((next_rng(ctx) & 0x003Fu) == 0u)
        set_direction_toward_player(bug, ctx);
}

static RastanManyArmedBugStepResult body_collision(
    RastanDcbIndex dcb, RastanDcbView *bug,
    RastanManyArmedBugSchedulerContext *ctx)
{
    RastanCollisionInput in;
    RastanBugCollisionOutcome out;

    if (Rastan_UnsignedCoordinateDistance(ctx->playerX, bug->x) >= 0x0100u ||
       Rastan_UnsignedCoordinateDistance(ctx->playerY, bug->y) >= 0x0140u){
        if (ctx->offscreen != 0)
            ctx->offscreen(dcb, ctx->offscreenUser);
        return RAST_BUG_STEP_OFFSCREEN;
    }

    if (ctx->collisionSharedState != 0)
    {
        if (!Rastan_BuildCollisionInput(ctx->collisionSharedState, &in))
            return RAST_BUG_STEP_UPDATED;
    }
    else
    {
        memset(&in, 0, sizeof(in));
        if (ctx->prepareCollisionInput == 0
           || !ctx->prepareCollisionInput(dcb, bug, &in, ctx->collisionInputUser))
            return RAST_BUG_STEP_UPDATED;
    }
    in.fireSwordSnapshotState = ctx->fireSwordSnapshotState;

    out = Rastan_ManyArmedBugEvaluateBodyCollision(bug, &in);
    Rastan_CollisionImportTargetWrites(dcb, bug, &out.actions);

    if (ctx->consumeCollisionResult != 0)
        ctx->consumeCollisionResult(
            dcb, bug, out.resultWord, &out.actions, ctx->collisionResultUser);

    if (out.killed)
    {
        /* $3498 reads the live DCB, not the scheduler's entry pose. */
        Rastan_DcbWrite(dcb, bug);
        if (ctx->killed != 0)
            ctx->killed(dcb, out.scoreUnits, ctx->killedUser);
        return RAST_BUG_STEP_KILLED;
    }

    return RAST_BUG_STEP_UPDATED;
}

static void process_attack_layer(
    RastanDcbIndex dcb, RastanDcbView *bug,
    RastanManyArmedBugSchedulerContext *ctx,
    bool chooserAllowed)
{
    if (chooserAllowed && (bug->action2 == 0u || bug->action2 == 4u))
    {
        /* $B400-$B425 rejects either distance BEFORE consuming RNG. */
        if (Rastan_ModularAttackDistance(ctx->playerX, bug->x) >= 100u ||
           Rastan_ModularAttackDistance(ctx->playerY, bug->y) >= 100u)
            return;
        uint16_t r = next_rng(ctx);
        bool admitted;
        if (ctx->chooseAttack)
        {
            admitted = ctx->chooseAttack(dcb, bug, r, ctx->attackUser);
            if (admitted)
                Rastan_ManyArmedBugBeginAttack(bug, ctx->playerX);
        }
        else
            admitted = Rastan_ManyArmedBugTryBeginAttack(bug, ctx->playerX, ctx->playerY, r);
        if (admitted)
        {
            /* $B454 JMP $B396: frame 0 executes in the same update. */
            ctx->bodyShape=0x031Bu; /* $B454 new-attack base */
            (void)Rastan_ManyArmedBugAdvanceAttack(bug, 0u);
        }
        return;
    }

    if (bug->action2 == 2u || bug->action2 == 6u)
    {
        uint16_t old = bug->step2;
        uint16_t r = (old == 14u) ? next_rng(ctx) : 0u;
        RastanBugAttackEvent ev = Rastan_ManyArmedBugAdvanceAttack(bug, r);
        if(ev==RAST_BUG_ATTACK_FINISHED)ctx->bodyShape=0x031Bu; /* $B380 */

        if (ev == RAST_BUG_ATTACK_SPAWN_PROJECTILE)
        {
            RastanBugProjectileSpawn spawn =
                Rastan_ManyArmedBugProjectileSpawn(bug);
            RastanDcbIndex child = Rastan_BugProjectileConstruct(&spawn);
            if (ctx->projectileSpawned != 0)
                ctx->projectileSpawned(
                    dcb, child, &spawn, ctx->projectileSpawnedUser);
        }
    }
}

RastanManyArmedBugStepResult Rastan_ManyArmedBugScheduledStep(
    RastanDcbIndex dcb, RastanManyArmedBugSchedulerContext *ctx)
{
    RastanDcbView bug;
    unsigned guard = 0;

    if (ctx == 0)
        return RAST_BUG_STEP_UNSUPPORTED;
    ctx->bodyShape = 0x031Bu;
    bug = Rastan_DcbRead(dcb);
    if (bug.type != 0x20u)
        return RAST_BUG_STEP_UNSUPPORTED;

    while (++guard <= 24u)
    {
        RastanManyArmedBugStepResult cr;

        switch (bug.action1)
        {
        case 0x00: /* grounded attack/draw state $B0A9 */
            ctx->bodyShape = 0x031Du;
            cr = body_collision(dcb, &bug, ctx);
            if (cr != RAST_BUG_STEP_UPDATED)
            {
                Rastan_DcbWrite(dcb, &bug);
                return cr;
            }
            process_attack_layer(dcb, &bug, ctx, false);
            Rastan_DcbWrite(dcb, &bug);
            return RAST_BUG_STEP_UPDATED;

        case 0x02: { /* ground classifier $B0B2 */
            RastanGroundClassResult g;
            if (ctx->terrainOps == 0)
                return RAST_BUG_STEP_UNSUPPORTED;
            g = Rastan_ResidentGroundClassify(&bug, ctx->terrainOps);
            Rastan_ManyArmedBugApplyGroundProbe(&bug, g.a, g.y);

            if (g.a >= 2u)
                continue; /* exact JMP into $0C/$08/$04 */

            /* class 0/1 reach $B11D after reverse/advance. */
            cr = body_collision(dcb, &bug, ctx);
            if (cr != RAST_BUG_STEP_UPDATED)
            {
                Rastan_DcbWrite(dcb, &bug);
                return cr;
            }
            update_ground_direction(&bug, ctx);
            /* $B11D-$B13A owns STEP1 before the attack layer. On a
             * same-update landing/settle tail, consume the NEW ground STEP1. */
            {
                static const RastanShapeId cycle[12] = {0x031C, 0x031C, 0x031C, 0x031D, 0x031D, 0x031D, 0x031E, 0x031E, 0x031E, 0x031D, 0x031D, 0x031D};
                uint16_t old = bug.step1;
                if (old >= 12u)
                    return RAST_BUG_STEP_UNSUPPORTED;
                ctx->bodyShape = cycle[old];
                bug.step1 = (uint16_t)(old == 11u ? 0u : old + 1u);
            }
            process_attack_layer(dcb, &bug, ctx, true);
            Rastan_DcbWrite(dcb, &bug);
            return RAST_BUG_STEP_UPDATED;
        }

        case 0x04: { /* rise: collision before movement */
            uint16_t old = bug.step1;
            if (old >= 4u)
            {
                Rastan_ManyArmedBugAdvanceLeapRise(&bug);
                continue;
            }
            cr = body_collision(dcb, &bug, ctx);
            if (cr != RAST_BUG_STEP_UPDATED)
            {
                Rastan_DcbWrite(dcb, &bug);
                return cr;
            }
            Rastan_ManyArmedBugAdvanceLeapRise(&bug);
            Rastan_DcbWrite(dcb, &bug);
            return RAST_BUG_STEP_UPDATED;
        }

        case 0x06: {
            uint16_t old = bug.step1;
            if (old >= 4u)
            {
                Rastan_ManyArmedBugAdvanceLeapFall(&bug);
                continue;
            }
            cr = body_collision(dcb, &bug, ctx);
            if (cr != RAST_BUG_STEP_UPDATED)
            {
                Rastan_DcbWrite(dcb, &bug);
                return cr;
            }
            Rastan_ManyArmedBugAdvanceLeapFall(&bug);
            Rastan_DcbWrite(dcb, &bug);
            return RAST_BUG_STEP_UPDATED;
        }

        case 0x08: {
            uint16_t old = bug.step1;
            if (old >= 4u)
            {
                Rastan_ManyArmedBugAdvanceFallStart(&bug);
                continue;
            }
            cr = body_collision(dcb, &bug, ctx);
            if (cr != RAST_BUG_STEP_UPDATED)
            {
                Rastan_DcbWrite(dcb, &bug);
                return cr;
            }
            Rastan_ManyArmedBugAdvanceFallStart(&bug);
            Rastan_DcbWrite(dcb, &bug);
            return RAST_BUG_STEP_UPDATED;
        }

        case 0x0A: { /* $B24B: terrain first; no-ground collision before +6 */
            RastanResidentLandingProbe l;
            if (ctx->terrainMemory == 0)
                return RAST_BUG_STEP_UNSUPPORTED;
            l = Rastan_ResidentLanding368C(&bug, ctx->terrainMemory);
            if (l.terrain.carrySet)
            {
                Rastan_ManyArmedBugApplyFallGround(&bug, true, l.rawDp0E);
                continue; /* shipping JMP ground state same update */
            }
            cr = body_collision(dcb, &bug, ctx);
            if (cr != RAST_BUG_STEP_UPDATED)
            {
                Rastan_DcbWrite(dcb, &bug);
                return cr;
            }
            Rastan_ManyArmedBugApplyFallGround(&bug, false, l.rawDp0E);
            Rastan_DcbWrite(dcb, &bug);
            return RAST_BUG_STEP_UPDATED;
        }

        case 0x0C: { /* step-up moves first, then collision */
            uint16_t before = bug.action1;
            Rastan_ManyArmedBugAdvanceStepUp(&bug);
            if (before != bug.action1)
                continue;
            cr = body_collision(dcb, &bug, ctx);
            if (cr != RAST_BUG_STEP_UPDATED)
            {
                Rastan_DcbWrite(dcb, &bug);
                return cr;
            }
            Rastan_DcbWrite(dcb, &bug);
            return RAST_BUG_STEP_UPDATED;
        }

        case 0x0E: { /* settle moves first, then collision */
            uint16_t old = bug.step1;
            Rastan_ManyArmedBugAdvanceStepSettle(&bug);
            if (old >= 4u)
                continue;
            cr = body_collision(dcb, &bug, ctx);
            if (cr != RAST_BUG_STEP_UPDATED)
            {
                Rastan_DcbWrite(dcb, &bug);
                return cr;
            }
            Rastan_DcbWrite(dcb, &bug);
            return RAST_BUG_STEP_UPDATED;
        }

        default:
            return RAST_BUG_STEP_UNSUPPORTED;
        }
    }

    return RAST_BUG_STEP_UNSUPPORTED;
}

static RastanTerrainProbeSetup projectile_probe(const RastanDcbView *p)
{
    RastanTerrainProbeSetup s = {0, 0, 0, 0, 0, 0};
    s.anchorX = p->x;
    s.anchorY = p->y;
    s.raw50 = -1;
    s.raw52 = 1;
    s.raw54 = -1;
    s.raw56 = 1;
    return s;
}

static RastanBugProjectileStepResult convert_to_impact(
    RastanDcbIndex dcb, RastanDcbView *p,
    RastanManyArmedBugSchedulerContext *ctx)
{
    RastanImpactFrame f;
    p->type = 0x24u;
    p->step1 = 0u;

    /* Shipping $B71A JMP $B7BF: first impact frame runs immediately. */
    f = Rastan_ImpactAdvance(p);
    if (f.firstFrameSetup)
    {
        if (ctx->viewEventServices != 0)
            (void)Rastan_DcbViewEventEmitImpact(dcb, p, ctx->viewEventServices);
        /* Pass315: legacy impactFirstFrame is ABI/history only. */
    }
    if (f.draw && ctx->submitShape != 0)
        ctx->submitShape(dcb, f.shape, p->x, p->y, ctx->shapeUser);

    Rastan_DcbWrite(dcb, p);
    return RAST_BUG_PROJECTILE_IMPACT;
}

RastanBugProjectileStepResult Rastan_BugProjectileScheduledStep(
    RastanDcbIndex dcb, RastanManyArmedBugSchedulerContext *ctx)
{
    RastanDcbView p;
    RastanCollisionInput in;
    RastanBugProjectileCollisionOutcome co;
    RastanTerrainProbeSetup probe;
    uint16_t clear;
    int16_t drawX, drawY;
    RastanShapeId shape;

    if (ctx == 0)
        return RAST_BUG_PROJECTILE_UNSUPPORTED;
    p = Rastan_DcbRead(dcb);
    if (p.type != 0x22u)
        return RAST_BUG_PROJECTILE_UNSUPPORTED;

    if (ctx->collisionSharedState != 0 || ctx->prepareCollisionInput != 0)
    {
        bool prepared;
        if (ctx->collisionSharedState != 0)
            prepared = Rastan_BuildCollisionInput(ctx->collisionSharedState, &in);
        else
        {
            memset(&in, 0, sizeof(in));
            prepared = ctx->prepareCollisionInput(dcb, &p, &in, ctx->collisionInputUser);
        }
        if (prepared)
        {
            in.fireSwordSnapshotState = ctx->fireSwordSnapshotState;
            co = Rastan_BugProjectileEvaluateCollision(&p, &in);
            Rastan_CollisionImportTargetWrites(dcb, &p, &co.actions);
            if (ctx->consumeCollisionResult != 0)
                ctx->consumeCollisionResult(
                    dcb, &p, co.resultWord, &co.actions, ctx->collisionResultUser);
            if (co.convertToImpact)
                return convert_to_impact(dcb, &p, ctx);
        }
    }

    if (ctx->terrainMemory == 0)
        return RAST_BUG_PROJECTILE_UNSUPPORTED;
    probe = projectile_probe(&p);

    if (p.action1 == 0u)
        clear = Rastan_TerrainPrimitive3750WithX(
            &probe, 0, -3, ctx->terrainMemory);
    else if (p.action1 == 2u)
        clear = Rastan_TerrainPrimitive36F9WithX(
            &probe, 0, +3, ctx->terrainMemory);
    else
        return RAST_BUG_PROJECTILE_UNSUPPORTED;

    if (clear == 0u)
        return convert_to_impact(dcb, &p, ctx);

    drawX = p.x;
    drawY = p.y;
    shape = Rastan_BugProjectileAdvance(&p);
    if (ctx->submitShape != 0)
        ctx->submitShape(dcb, shape, drawX, drawY, ctx->shapeUser);
    Rastan_DcbWrite(dcb, &p);
    return RAST_BUG_PROJECTILE_UPDATED;
}

