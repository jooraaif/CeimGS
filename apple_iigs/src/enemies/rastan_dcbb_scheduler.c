/*
 CeimGS - Climbing warrior dispatch

 Coordinate native movement, melee and rendering services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbb_scheduler.h"
#include "rastan_resident_range.h"

#include <string.h>

static const RastanShapeId kGroundShapes[8]={
    0x0706,0x0706,0x0707,0x0707,0x0708,0x0708,0x0707,0x0707
};

static uint16_t next_rng(RastanDcbbSchedulerContext *c)
{
    return (c != 0 && c->rng != 0) ? c->rng(c->rngUser) : 0u;
}

static bool prepare_collision(
    RastanDcbIndex d, const RastanDcbView *f,
    RastanDcbbSchedulerContext *c, RastanCollisionInput *in)
{
    if (c->collisionSharedState != 0)
    {
        if (!Rastan_BuildCollisionInput(c->collisionSharedState, in))
            return false;
    }
    else
    {
        memset(in, 0, sizeof(*in));
        if (c->prepareCollisionInput == 0
           || !c->prepareCollisionInput(d, f, in, c->collisionInputUser))return false;
    }
    in->fireSwordSnapshotState = c->fireSwordSnapshotState;
    return true;
}

static void emit_weapon(
    RastanDcbIndex d, const RastanDcbbWeaponFrame *w,
    RastanDcbbSchedulerContext *c)
{
    if (c->submitWeapon != 0)
        c->submitWeapon(d, w, c->weaponUser);
}

static void emit_body(
    RastanDcbIndex d, RastanShapeId s, const RastanDcbView *f,
    RastanDcbbSchedulerContext *c)
{
    if (c->submitBodyShape == 0 || s == 0u)
        return;
    /* Released DCBB $F90E-$F952: torso, $FC9C legs, then head.
     * $F7E4 uses crouched legs/head; $F49C rope frames stand alone. */
    if (s >= 0x0715u && s <= 0x0718u)
    {
        c->submitBodyShape(d, s, (int16_t)(f->x + (f->face == 0u ? 1 : 0)), f->y, f->face, c->bodyUser);
        return;
    }
    c->submitBodyShape(d, s, f->x, f->y, f->face, c->bodyUser);
    c->submitBodyShape(d, s >= 0x070Eu ? 0x0714u : c->lowerBodyShape,
        f->x, f->y, f->face, c->bodyUser);
    c->submitBodyShape(d, 0x070Cu, (int16_t)(f->x + ((int16_t)f->face < 0 ? 1 : 0)),
        (int16_t)(f->y - (s >= 0x070Eu ? 13 : 15)), f->face, c->bodyUser);
}

/* Exact shared resident helper `$A276`. */
static void update_ground_direction(
    RastanDcbView *f, RastanDcbbSchedulerContext *c)
{
    int32_t dx = (int32_t)(uint16_t)c->playerX - (uint16_t)f->x;

    if (dx >= -48 && dx < 48)
        f->face = (dx >= 0) ? 0x8000u : 0u;
    else
        f->face = ((int16_t)f->xtra1 < 0) ? 0u : 0x8000u;

    if ((next_rng(c) & 0x003Fu) == 0u)
    {
        if ((uint16_t)c->playerX >= (uint16_t)f->x)
        {
            f->xtra1 = 2u;
            f->face = 0x8000u;
        }
        else
        {
            f->xtra1 = (uint16_t)(int16_t)-2;
            f->face = 0u;
        }
    }
}

static RastanDcbbScheduledResult consume_hit(
    RastanDcbIndex d, RastanDcbView *f,
    const RastanDcbbCollisionOutcome *co,
    RastanDcbbSchedulerContext *c)
{
    Rastan_CollisionImportTargetWrites(d, f, &co->actions);

    if (c->consumeCollisionResult != 0)
        c->consumeCollisionResult(
            d, f, co->resultWord, &co->actions, c->collisionResultUser);

    if (co->hit == RAST_DCBB_HIT_KILLED)
    {
        /* $3498 reads the live DCB, not the scheduler's entry pose. */
        Rastan_DcbWrite(d, f);
        if (c->killed != 0)
            c->killed(d, RAST_DCBB_SCORE_UNITS, c->killedUser);
        return RAST_DCBB_SCHEDULED_KILLED;
    }
    if (co->hit == RAST_DCBB_HIT_SURVIVED)
    {
        /* $F6BE/$F798/$FA18 publish LIFE before the sampled hurt call. */
        Rastan_DcbWrite(d, f);
        if (c->nonlethalHit != 0)
            c->nonlethalHit(d, c->nonlethalUser);
        /* Released DCBB $FA2E-$FA51: grounded survivors sometimes reverse
         * velocity and install XTRA3=8. Mutate the current typed view before
         * its publication; a host write here would be overwritten. */
        if (f->action1 < 3u && (next_rng(c) & 1u) != 0u)
        {
            f->xtra1 = (uint16_t)(0u - f->xtra1);
            f->xtra3 = 8u;
        }
    }
    return RAST_DCBB_SCHEDULED_UPDATED;
}

static RastanDcbbScheduledResult normal_collision(
    RastanDcbIndex d, RastanDcbView *f, RastanDcbbSchedulerContext *c)
{
    RastanCollisionInput in;
    RastanDcbbCollisionOutcome co;

    /* `$F9C1` strict offscreen window. */
    if (Rastan_UnsignedCoordinateDistance(c->playerX, f->x) >= 0x0100u ||
       Rastan_UnsignedCoordinateDistance(c->playerY, f->y) >= 0x0140u){
        if (c->offscreen != 0)
            c->offscreen(d, c->offscreenUser);
        return RAST_DCBB_SCHEDULED_OFFSCREEN;
    }

    if (!prepare_collision(d, f, c, &in))
        return RAST_DCBB_SCHEDULED_UPDATED;

    co = Rastan_DcbbEvaluateBodyCollision(f, &in);
    return consume_hit(d, f, &co, c);
}

static RastanDcbbScheduledResult attack_collision(
    RastanDcbIndex d, RastanDcbView *f,
    RastanDcbbSchedulerContext *c,
    RastanDcbbWeaponFrame *weaponOut)
{
    RastanCollisionInput in;
    RastanDcbbCollisionOutcome co;

    memset(weaponOut, 0, sizeof(*weaponOut));
    if (!prepare_collision(d, f, c, &in))
    {
        *weaponOut = Rastan_DcbbComposeWeaponFrame(f);
        return RAST_DCBB_SCHEDULED_UPDATED;
    }

    co = Rastan_DcbbEvaluateAttackCollision(f, &in);
    *weaponOut = co.weapon;
    return consume_hit(d, f, &co, c);
}

static bool direct_rope_present(
    const RastanDcbView *f, RastanDcbbSchedulerContext *c)
{
    RastanTerrainProbeSetup s;
    if (c->terrainMemory == 0)
        return false;
    s = Rastan_DcbbBuildDirectProbeF99A(f);
    return Rastan_DcbbRopeSampleFC59(&s, c->terrainMemory) != 0u;
}

static RastanDcbbScheduledResult process_attack(
    RastanDcbIndex d, RastanDcbView *f, RastanDcbbSchedulerContext *c)
{
    RastanDcbbAttackStep step;
    RastanDcbbWeaponFrame weapon;
    RastanDcbbScheduledResult cr;
    uint16_t oldFrame;
    RastanShapeId body = 0;

    if (f->action2 == 0u)
    {
        RastanDcbbAttackChoice choice;
        bool clearance = false;

        /* $F846 decrements XTRA3 before proximity and RNG admission. */
        if (!Rastan_DcbbAttackReady(f, c->playerX, c->playerY))
        {
            weapon = Rastan_DcbbComposeWeaponFrame(f);
            emit_weapon(d, &weapon, c);
            emit_body(d, 0x0700u, f, c);
            return RAST_DCBB_SCHEDULED_UPDATED;
        }

        {
            uint16_t r = next_rng(c);
            uint16_t slot = (r & 0x0006u) >> 1;

            if (slot == 0u)
            {
                RastanTerrainProbeSetup s;
                if (c->terrainMemory == 0)
                    return RAST_DCBB_SCHEDULED_UNSUPPORTED;
                s = Rastan_DcbbBuildClearanceProbeFC32(f);
                clearance =
                    Rastan_DcbbProbe37B1(&s, -32, c->terrainMemory) == -32;
            }

            choice = Rastan_DcbbChooseAttack(
                f, c->playerX, c->playerY, r, clearance);
        }

        if (choice == RAST_DCBB_ATTACK_NONE)
        {
            weapon = Rastan_DcbbComposeWeaponFrame(f);
            emit_weapon(d, &weapon, c);
            emit_body(d, 0x0700u, f, c);
            return RAST_DCBB_SCHEDULED_UPDATED;
        }
        if (choice == RAST_DCBB_ATTACK_STANDING)
            c->lowerBodyShape = 0x0706u;
        /* Shipping choice labels tail-enter frame 0 now. */
    }

    oldFrame = f->step2;

    switch (f->action2)
    {
    case RAST_DCBB_FIGHTER_ATTACK_STANDING:
        step = Rastan_DcbbAdvanceStandingAttack(f);
        if (step == RAST_DCBB_ATTACK_STEP_COMPLETE)
        {
            c->lowerBodyShape = 0x0706u;
            weapon = Rastan_DcbbComposeWeaponFrame(f);
            emit_weapon(d, &weapon, c);
            emit_body(d, 0x0700u, f, c);
            return RAST_DCBB_SCHEDULED_UPDATED;
        }
        body = Rastan_DcbbCurrentBodyShape(f);
        break;

    case RAST_DCBB_FIGHTER_ATTACK_JUMPING:
        step = Rastan_DcbbAdvanceJumpAttack(f);
        if (step == RAST_DCBB_ATTACK_STEP_COMPLETE)
        {
            c->lowerBodyShape = 0x0706u;
            weapon = Rastan_DcbbComposeWeaponFrame(f);
            emit_weapon(d, &weapon, c);
            emit_body(d, 0x0700u, f, c);
            return RAST_DCBB_SCHEDULED_UPDATED;
        }
        c->lowerBodyShape = 0x070Bu;
        body = g_rastanDcbbStandingAttackShapes[oldFrame];
        break;

    case RAST_DCBB_FIGHTER_ATTACK_LOW:
        step = Rastan_DcbbAdvanceLowAttack(f);
        if (step == RAST_DCBB_ATTACK_STEP_COMPLETE)
        {
            c->lowerBodyShape = 0x0706u;
            weapon = Rastan_DcbbComposeWeaponFrame(f);
            emit_weapon(d, &weapon, c);
            emit_body(d, 0x0700u, f, c);
            return RAST_DCBB_SCHEDULED_UPDATED;
        }
        body = Rastan_DcbbCurrentBodyShape(f);
        break;

    default:
        return RAST_DCBB_SCHEDULED_UNSUPPORTED;
    }

    cr = attack_collision(d, f, c, &weapon);
    if (cr != RAST_DCBB_SCHEDULED_UPDATED)
        return cr;

    emit_weapon(d, &weapon, c);
    emit_body(d, body, f, c);

    /* Shipping increments STEP2 only after `$3FC1` and weapon draw. */
    f->step2 = (uint16_t)(oldFrame + 1u);
    return RAST_DCBB_SCHEDULED_UPDATED;
}

RastanDcbbScheduledResult Rastan_DcbbScheduledStep(
    RastanDcbIndex d, RastanDcbbSchedulerContext *c)
{
    RastanDcbView f;
    unsigned guard = 0;

    if (c == 0 || c->terrainMemory == 0)
        return RAST_DCBB_SCHEDULED_UNSUPPORTED;

    c->lowerBodyShape = 0x070Bu;
    f = Rastan_DcbRead(d);
    if (f.action1 == RAST_DCBB_FIGHTER_COMBAT_DRAW)
        c->lowerBodyShape = 0x0706u;
    if (f.type != 0x2Au)
        return RAST_DCBB_SCHEDULED_UNSUPPORTED;

    while (++guard <= 32u)
    {
        RastanDcbbScheduledResult cr;

        switch (f.action1)
        {
        case RAST_DCBB_FIGHTER_COMBAT_DRAW:
        case RAST_DCBB_FIGHTER_COMBAT_DRAW_ALIAS:
            cr = process_attack(d, &f, c);
            Rastan_DcbWrite(d, &f);
            return cr;

        case RAST_DCBB_FIGHTER_GROUND_MOVE: {
            RastanTerrainProbeSetup s;
            RastanGroundClassResult g;
            uint16_t oldStep;

            /* `$F0C3`: `$F99A/$F53E` direct rope-down capture first. */
            if (Rastan_DcbbTryCaptureRopeDown(
                    &f, direct_rope_present(&f, c)))
                continue;

            s = Rastan_DcbbBuildGroundProbeF967(&f);
            g = Rastan_DcbbClassifyGroundFA63(
                (uint16_t)(f.xtra1 ^ 0x8000u), &s, c->terrainMemory);
            Rastan_DcbbApplyGroundProbe(
                &f, (RastanDcbbGroundProbeResult)g.a, g.y);

            if (g.a >= 2u)
                continue; /* shipping tail-JMP into selected state */

            cr = normal_collision(d, &f, c);
            if (cr != RAST_DCBB_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(d, &f);
                return cr;
            }

            update_ground_direction(&f, c);

            oldStep = f.step1;
            f.step1 = (uint16_t)(oldStep + 1u);
            if (oldStep == 7u)
                f.step1 = 0u;
            c->lowerBodyShape = kGroundShapes[oldStep & 7u];

            cr = process_attack(d, &f, c);
            Rastan_DcbWrite(d, &f);
            return cr;
        }

        case RAST_DCBB_FIGHTER_LEAP_RISE:
            if (Rastan_DcbbTryCaptureRopeDown(
                    &f, direct_rope_present(&f, c)))
                continue;
            if (f.step1 >= 4u)
            {
                Rastan_DcbbAdvanceLeapRise(&f);
                continue;
            }
            cr = normal_collision(d, &f, c);
            if (cr != RAST_DCBB_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(d, &f);
                return cr;
            }
            Rastan_DcbbAdvanceLeapRise(&f);
            {
                RastanDcbbWeaponFrame w = Rastan_DcbbComposeWeaponFrame(&f);
                emit_weapon(d, &w, c);
                emit_body(d, 0x0700u, &f, c);
            }
            Rastan_DcbWrite(d, &f);
            return RAST_DCBB_SCHEDULED_UPDATED;

        case RAST_DCBB_FIGHTER_LEAP_FALL:
            if (Rastan_DcbbTryCaptureRopeDown(
                    &f, direct_rope_present(&f, c)))
                continue;
            if (f.step1 >= 4u)
            {
                Rastan_DcbbAdvanceLeapFall(&f);
                continue;
            }
            cr = normal_collision(d, &f, c);
            if (cr != RAST_DCBB_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(d, &f);
                return cr;
            }
            Rastan_DcbbAdvanceLeapFall(&f);
            {
                RastanDcbbWeaponFrame w = Rastan_DcbbComposeWeaponFrame(&f);
                emit_weapon(d, &w, c);
                emit_body(d, 0x0700u, &f, c);
            }
            Rastan_DcbWrite(d, &f);
            return RAST_DCBB_SCHEDULED_UPDATED;

        case RAST_DCBB_FIGHTER_LEDGE_FALL_START:
            if (f.step1 >= 4u)
            {
                Rastan_DcbbAdvanceLedgeFallStart(&f);
                continue;
            }
            cr = normal_collision(d, &f, c);
            if (cr != RAST_DCBB_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(d, &f);
                return cr;
            }
            Rastan_DcbbAdvanceLedgeFallStart(&f);
            {
                RastanDcbbWeaponFrame w = Rastan_DcbbComposeWeaponFrame(&f);
                emit_weapon(d, &w, c);
                emit_body(d, 0x0700u, &f, c);
            }
            Rastan_DcbWrite(d, &f);
            return RAST_DCBB_SCHEDULED_UPDATED;

        case RAST_DCBB_FIGHTER_LEDGE_FALL: {
            RastanTerrainProbeSetup s =
                Rastan_DcbbBuildGroundProbeF967(&f);
            RastanTerrain368CResult p =
                Rastan_TerrainPrimitive368C(&s, 0, 0, c->terrainMemory);

            if (p.carrySet)
            {
                Rastan_DcbbApplyLedgeGroundProbe(&f, true, 25);
                continue; /* `$F2E9 JMP $F0C3` */
            }

            cr = normal_collision(d, &f, c);
            if (cr != RAST_DCBB_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(d, &f);
                return cr;
            }
            Rastan_DcbbApplyLedgeGroundProbe(&f, false, 25);
            {
                RastanDcbbWeaponFrame w = Rastan_DcbbComposeWeaponFrame(&f);
                emit_weapon(d, &w, c);
                emit_body(d, 0x0700u, &f, c);
            }
            Rastan_DcbWrite(d, &f);
            return RAST_DCBB_SCHEDULED_UPDATED;
        }

        case RAST_DCBB_FIGHTER_STEP_UP: {
            uint16_t before = f.action1;
            Rastan_DcbbAdvanceStepUp(&f);
            if (before != f.action1)
                continue; /* step-up -> settle tail */
            cr = normal_collision(d, &f, c);
            if (cr != RAST_DCBB_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(d, &f);
                return cr;
            }
            {
                RastanDcbbWeaponFrame w = Rastan_DcbbComposeWeaponFrame(&f);
                emit_weapon(d, &w, c);
                emit_body(d, 0x0700u, &f, c);
            }
            Rastan_DcbWrite(d, &f);
            return RAST_DCBB_SCHEDULED_UPDATED;
        }

        case RAST_DCBB_FIGHTER_STEP_SETTLE: {
            uint16_t before = f.action1;
            Rastan_DcbbAdvanceStepSettle(&f);
            if (before != f.action1)
                continue; /* settle -> ground tail */
            cr = normal_collision(d, &f, c);
            if (cr != RAST_DCBB_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(d, &f);
                return cr;
            }
            {
                RastanDcbbWeaponFrame w = Rastan_DcbbComposeWeaponFrame(&f);
                emit_weapon(d, &w, c);
                emit_body(d, 0x0700u, &f, c);
            }
            Rastan_DcbWrite(d, &f);
            return RAST_DCBB_SCHEDULED_UPDATED;
        }

        case RAST_DCBB_FIGHTER_ROPE_ATTACH: {
            RastanTerrainProbeSetup s =
                Rastan_DcbbBuildDirectProbeF99A(&f);
            uint16_t probeA;
            int16_t dy, dx;

            if (Rastan_DcbbTryCaptureRope(
                    &f, Rastan_DcbbRopeSampleFC59(&s, c->terrainMemory) != 0u))
                continue; /* tail into rope-up */

            if (f.step1 >= 6u)
            {
                (void)Rastan_DcbbAdvanceRopeAttachSearch(&f, 0);
                continue; /* tail ledge-start */
            }

            probeA = Rastan_DcbbRopeAttachProbeValue(&f);
            dy = Rastan_DcbbProbe37B1(&s, (int16_t)probeA, c->terrainMemory);
            (void)Rastan_DcbbAdvanceRopeAttachSearch(&f, dy);

            /*
             * `$F403..$F41D`: same pre-correction `$F99A` scratch record.
             */
            dx = ((int16_t)f.xtra1 < 0)
                ? (int16_t)Rastan_TerrainPrimitive3750WithX(
                    &s, 0, -3, c->terrainMemory)
                : (int16_t)Rastan_TerrainPrimitive36F9WithX(
                    &s, 0, +3, c->terrainMemory);
            f.x = (int16_t)(f.x + dx);

            cr = normal_collision(d, &f, c);
            if (cr != RAST_DCBB_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(d, &f);
                return cr;
            }
            {
                RastanDcbbWeaponFrame w = Rastan_DcbbComposeWeaponFrame(&f);
                emit_weapon(d, &w, c);
                emit_body(d, 0x0700u, &f, c);
            }
            Rastan_DcbWrite(d, &f);
            return RAST_DCBB_SCHEDULED_UPDATED;
        }

        case RAST_DCBB_FIGHTER_ROPE_CLIMB_UP: {
            RastanDcbbRopeContinuity rc;

            cr = normal_collision(d, &f, c);
            if (cr != RAST_DCBB_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(d, &f);
                return cr;
            }

            rc = Rastan_DcbbRopeContinuityF4CD(&f, c->terrainMemory);
            Rastan_DcbbApplyRopeUpContinuity(&f, rc);

            if (rc == RAST_DCBB_ROPE_REVERSE_CLIMB)
            {
                RastanShapeId shape = Rastan_DcbbAdvanceRopeDownFrame(&f);
                emit_body(d, shape, &f, c);
                Rastan_DcbWrite(d, &f);
                return RAST_DCBB_SCHEDULED_UPDATED;
            }
            if (rc == RAST_DCBB_ROPE_DETACH_LEFT ||
               rc == RAST_DCBB_ROPE_DETACH_RIGHT)
                continue;

            {
                RastanShapeId shape = Rastan_DcbbAdvanceRopeUpFrame(&f);
                emit_body(d, shape, &f, c);
            }
            Rastan_DcbWrite(d, &f);
            return RAST_DCBB_SCHEDULED_UPDATED;
        }

        case RAST_DCBB_FIGHTER_ROPE_CLIMB_DOWN: {
            RastanDcbbRopeContinuity rc;

            cr = normal_collision(d, &f, c);
            if (cr != RAST_DCBB_SCHEDULED_UPDATED)
            {
                Rastan_DcbWrite(d, &f);
                return cr;
            }

            rc = Rastan_DcbbRopeContinuityF4CD(&f, c->terrainMemory);
            Rastan_DcbbApplyRopeDownContinuity(&f, rc);

            if (rc == RAST_DCBB_ROPE_REVERSE_CLIMB)
            {
                RastanShapeId shape = Rastan_DcbbAdvanceRopeUpFrame(&f);
                emit_body(d, shape, &f, c);
                Rastan_DcbWrite(d, &f);
                return RAST_DCBB_SCHEDULED_UPDATED;
            }
            if (rc == RAST_DCBB_ROPE_DETACH_LEFT ||
               rc == RAST_DCBB_ROPE_DETACH_RIGHT)
                continue;

            {
                RastanShapeId shape = Rastan_DcbbAdvanceRopeDownFrame(&f);
                emit_body(d, shape, &f, c);
            }
            Rastan_DcbWrite(d, &f);
            return RAST_DCBB_SCHEDULED_UPDATED;
        }

        default:
            return RAST_DCBB_SCHEDULED_UNSUPPORTED;
        }
    }

    return RAST_DCBB_SCHEDULED_UNSUPPORTED;
}

