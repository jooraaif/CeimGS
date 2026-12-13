/*
 CeimGS - Ground warrior dispatch

 Coordinate native warrior movement, combat and drawing.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_ground_warrior_scheduler.h"

#include <string.h>

static uint16_t unsigned_delta16(int16_t a, int16_t b)
{
    /* $A21A/$A88D use carry, not the subtraction sign bit. */
    const uint16_t ua = (uint16_t)a, ub = (uint16_t)b;
    return ua >= ub ? (uint16_t)(ua - ub) : (uint16_t)(ub - ua);
}

static bool in_body_collision_window(
    const RastanDcbView *actor,
    const RastanGroundWarriorSchedulerContext *ctx)
{
    /*
     * Shipping window helpers $A21A / $A88D:
     *   abs(dx) < $0100
     *   abs(dy) < $0140
     */
    return unsigned_delta16(ctx->playerX, actor->x) < 0x0100u
        && unsigned_delta16(ctx->playerY, actor->y) < 0x0140u;
}

/* $A21A and $A88D share the window test; only $A21A combines it
 * with a body collision. $A8BF is a body query without a window gate. */
static RastanGroundWarriorStepResult collide(
    RastanDcbIndex dcb, RastanDcbView *actor,
    RastanGroundWarriorSchedulerContext *ctx,
    bool secondary, uint16_t frame)
{
    RastanCollisionInput input;
    RastanGroundWarriorCollisionOutcome outcome;

    if (ctx->collisionSharedState != 0)
    {
        if (!Rastan_BuildCollisionInput(ctx->collisionSharedState, &input))
            return RAST_GW_STEP_UPDATED;
    }
    else
    {
        memset(&input, 0, sizeof(input));
        if (ctx->prepareCollisionInput == 0 ||
           !ctx->prepareCollisionInput(dcb, actor, &input, ctx->collisionInputUser))
            return RAST_GW_STEP_UPDATED;
    }
    input.fireSwordSnapshotState = ctx->fireSwordSnapshotState;
    outcome = Rastan_GroundWarriorEvaluateCollision(actor, secondary, frame, &input);
    Rastan_CollisionImportTargetWrites(dcb, actor, &outcome.actions);
    /* Publish the actual query pose before side effects allocate objects.
     * Terminal scoring/destruction is dispatched once after this owner returns. */
    Rastan_DcbWrite(dcb, actor);
    if (ctx->consumeCollisionResult != 0)
        ctx->consumeCollisionResult(dcb, actor, &outcome, ctx->collisionResultUser);
    return outcome.killed ? RAST_GW_STEP_KILLED : RAST_GW_STEP_UPDATED;
}

static RastanGroundWarriorStepResult body_check(
    RastanDcbIndex dcb, RastanDcbView *actor,
    RastanGroundWarriorSchedulerContext *ctx, bool checkWindow)
{
    if (checkWindow && !in_body_collision_window(actor, ctx))
        return RAST_GW_STEP_OFFSCREEN;
    if (actor->type == RAST_GREEN_WARRIOR_TYPE && ctx->airAttack &&
       (actor->action1 == RAST_GROUND_WARRIOR_FALL_START ||
        actor->action1 == RAST_GROUND_WARRIOR_FALL_CONTINUE)) {
        const uint16_t pose = ctx->airAttack(dcb, actor, ctx->attackUser);
        if (pose > 0u && pose <= 9u)
        {
            ctx->airAttackFrame = pose;
            return collide(dcb, actor, ctx, true, (uint16_t)(pose - 1u));
        }
    }
    return collide(dcb, actor, ctx, false, 0u);
}

static RastanGroundWarriorStepResult run_motion(
    RastanDcbIndex dcb, RastanDcbView *actor,
    RastanGroundWarriorSchedulerContext *ctx)
{
    unsigned guard = 0;
    RastanGroundWarriorStepResult result;
    const bool green = actor->type == 0x02u;

    /* The original controller can tail-jump into another action within
     * one dispatch. Model those transitions in this loop rather than
     * deferring every state change to the next tick. The guard is a host
     * safety bound, not an original animation duration. */
    while (++guard <= 16u)
    {
        switch (actor->action1)
        {
        case RAST_GROUND_WARRIOR_GROUND_MOVE: {
            RastanGroundClassResult g;

            if (ctx->terrainOps == 0)
                return RAST_GW_STEP_UNSUPPORTED;

            g = Rastan_ResidentGroundClassify(actor, ctx->terrainOps);
            Rastan_GroundWarriorApplyProbe(
                actor, (RastanGroundProbeResult)g.a, g.y);

            if (g.a == RAST_GROUND_REVERSE
               || g.a == RAST_GROUND_ADVANCE) {
                static const uint16_t cycle[8] = {5, 5, 6, 6, 7, 7, 6, 6};
                /* $9DFE: green body/window before direction RNG.
                 * $A44E: sword body on advance only, no window here. */
                if (green || g.a == RAST_GROUND_ADVANCE)
                {
                    result = body_check(dcb, actor, ctx, green);
                    if (result != RAST_GW_STEP_UPDATED)
                        return result;
                }
                /* $A276 uses unsigned coordinate carry/comparison. */
                /* Visible facing and movement direction are independent:
                 * an approaching player can change the displayed face
                 * without reversing XTRA1 until the retarget event. */
                int32_t dx = (int32_t)(uint16_t)ctx->playerX - (uint16_t)actor->x;
                actor->face = (dx >= -48 && dx < 48) ? (dx >= 0 ? 0x8000u : 0u) : ((int16_t)actor->xtra1 < 0 ? 0u : 0x8000u);
                if (ctx->rng && (ctx->rng(ctx->rngUser) & 63u) == 0u)
                {
                    const bool right = (uint16_t)ctx->playerX >= (uint16_t)actor->x;
                    actor->xtra1 = right ? 2u : 0xFFFEu;
                    actor->face = right ? 0x8000u : 0u;
                }
                ctx->lowerBodyShape = (uint16_t)((actor->type == 2u ? 0x0100u : 0x0200u) | cycle[actor->step1 & 7u]);
                actor->step1 = (uint16_t)((actor->step1 + 1u) & 7u);
                return RAST_GW_STEP_UPDATED;
            }

            /* $02 -> $04/$08/$0C are shipping same-update JMPs. */
            continue;
        }

        case RAST_GROUND_WARRIOR_LEAP_RISE: {
            uint16_t old = actor->step1;
            /* $9E44/$A4BE: active motion checks the entry pose. */
            if (old < 4u)
            {
                result = body_check(dcb, actor, ctx, green);
                if (result != RAST_GW_STEP_UPDATED)
                    return result;
            }
            if (old >= 4u && green && ctx->cliffLeap)
            {
                /* Optional enhanced launch joins the native long descent
                 * rather than returning to ground at the old elevation. */
                Rastan_GroundWarriorApplyProbe(actor, RAST_GW_PROBE_FALL_START, 0u);
                continue;
            }
            Rastan_GroundWarriorAdvanceLeapRise(actor);
            if (old >= 4u)
                continue; /* completed -> $06 */
            return RAST_GW_STEP_UPDATED;
        }

        case RAST_GROUND_WARRIOR_LEAP_FALL: {
            uint16_t old = actor->step1;
            /* $9EA0/$A51A: active motion checks the entry pose. */
            if (old < 4u)
            {
                result = body_check(dcb, actor, ctx, green);
                if (result != RAST_GW_STEP_UPDATED)
                    return result;
            }
            Rastan_GroundWarriorAdvanceLeapFall(actor);
            if (old >= 4u)
                continue; /* completed -> $02 */
            return RAST_GW_STEP_UPDATED;
        }

        case RAST_GROUND_WARRIOR_FALL_START: {
            uint16_t old = actor->step1;
            /* $9EEE/$A568: active motion checks the entry pose. */
            if (old < 4u)
            {
                result = body_check(dcb, actor, ctx, green);
                if (result != RAST_GW_STEP_UPDATED)
                    return result;
            }
            Rastan_GroundWarriorAdvanceFallStart(actor);
            if (old >= 4u)
                continue; /* completed -> $0A */
            return RAST_GW_STEP_UPDATED;
        }

        case RAST_GROUND_WARRIOR_FALL_CONTINUE: {
            RastanResidentLandingProbe landing;
            int16_t subtract;

            if (ctx->terrainMemory == 0)
                return RAST_GW_STEP_UNSUPPORTED;

            landing = Rastan_ResidentLanding368C(
                actor, ctx->terrainMemory);

            /*
             * Shipping:
             *
             * $02: CLC / SBC #$0014 -> subtract 21
             * $1E: CLC / SBC #$0018 -> subtract 25
             */
            subtract = (actor->type == 0x1Eu) ? 25 : 21;

            /* $9F4E/$A5C8: only the carry-clear falling path checks here.
             * Landing chains to the ground handler and its own checks. */
            if (!landing.terrain.carrySet)
            {
                result = body_check(dcb, actor, ctx, green);
                if (result != RAST_GW_STEP_UPDATED)
                    return result;
            }
            Rastan_GroundWarriorApplyFallGround(
                actor,
                landing.terrain.carrySet,
                landing.rawDp0E,
                subtract);

            if (landing.terrain.carrySet)
                continue; /* landing -> ground state same update */

            return RAST_GW_STEP_UPDATED;
        }

        case RAST_GROUND_WARRIOR_STEP_UP: {
            uint16_t beforeAction = actor->action1;
            /* $A5E4 checks at entry, even on a transition. $9FA5
             * instead checks the green warrior's updated pose. */
            if (!green)
            {
                result = body_check(dcb, actor, ctx, false);
                if (result != RAST_GW_STEP_UPDATED)
                    return result;
            }
            Rastan_GroundWarriorAdvanceStepUp(actor);
            if (beforeAction != actor->action1)
                continue; /* countdown completed -> settle */
            if (green)
                return body_check(dcb, actor, ctx, true);
            return RAST_GW_STEP_UPDATED;
        }

        case RAST_GROUND_WARRIOR_STEP_SETTLE: {
            uint16_t old = actor->step1;
            /* $A638 entry check versus $9FEE post-movement check. */
            if (!green)
            {
                result = body_check(dcb, actor, ctx, false);
                if (result != RAST_GW_STEP_UPDATED)
                    return result;
            }
            Rastan_GroundWarriorAdvanceStepSettle(actor);
            if (old >= 4u)
                continue; /* settle complete -> ground */
            if (green)
                return body_check(dcb, actor, ctx, true);
            return RAST_GW_STEP_UPDATED;
        }

        case RAST_GROUND_WARRIOR_COMBAT_OR_DRAW:
            ctx->lowerBodyShape = green ? 0x0105u : 0x0205u;
            return RAST_GW_STEP_UPDATED;
        case RAST_SWORD_WARRIOR_COMBAT_MACHINE:
            /* $A67F calls $A8BF before entering the attack dispatcher. */
            if (!green)
                return body_check(dcb, actor, ctx, false);
            return RAST_GW_STEP_UNSUPPORTED;
        default:
            return RAST_GW_STEP_UNSUPPORTED;
        }
    }

    return RAST_GW_STEP_UNSUPPORTED;
}

static RastanGroundWarriorStepResult attack_tail(
    RastanDcbIndex dcb, RastanDcbView *actor,
    RastanGroundWarriorSchedulerContext *ctx)
{
    const bool green = actor->type == 0x02u;
    RastanGroundWarriorStepResult result;
    uint16_t oldFrame;
    if (!green && !in_body_collision_window(actor, ctx))
        return RAST_GW_STEP_OFFSCREEN; /* $A68B -> $A88D, range only */

    if (actor->action2 == 0u)
    {
        if (green)
        {
            if (ctx->allowAttack && Rastan_GroundWarriorAttackInRange(actor, ctx->playerX, ctx->playerY) &&
               !ctx->allowAttack(dcb, actor, ctx->attackUser))return RAST_GW_STEP_UPDATED;
            if (!Rastan_GreenWarriorTryBeginAttack(actor, ctx->playerX, ctx->playerY))
            {
                if (!ctx->allowEarlyAttack || !ctx->allowEarlyAttack(dcb, actor, ctx->attackUser))
                    return RAST_GW_STEP_UPDATED;
                Rastan_GreenWarriorBeginAttack(actor);
            }
            ctx->lowerBodyShape = 0x0105u;
        }
        else
        {
            RastanSwordAttackChoice choice;
            if (!Rastan_GroundWarriorAttackInRange(actor, ctx->playerX, ctx->playerY))
            {
                if (!ctx->allowEarlyAttack || !ctx->allowEarlyAttack(dcb, actor, ctx->attackUser))
                    return RAST_GW_STEP_UPDATED;
                /* Anticipatory swing is standing: don't also add the
                 * native low offset or jumping arc outside native range. */
                choice = RAST_SWORD_CHOICE_STANDING;
            }
            else
            {
                if (ctx->rng == 0)
                    return RAST_GW_STEP_UPDATED;
                if (ctx->allowAttack && !ctx->allowAttack(dcb, actor, ctx->attackUser))
                    return RAST_GW_STEP_UPDATED;
                choice = Rastan_SwordWarriorChooseAttack(
                    actor, ctx->playerX, ctx->playerY, ctx->rng(ctx->rngUser));
            }
            if (choice == RAST_SWORD_CHOICE_NONE)
                return RAST_GW_STEP_UPDATED;
            Rastan_SwordWarriorBeginAttack(actor, choice);
        }
    }

    if (!green &&
       actor->action2 != RAST_SWORD_WARRIOR_ATTACK_STANDING &&
       actor->action2 != RAST_SWORD_WARRIOR_ATTACK_JUMPING &&
       actor->action2 != RAST_SWORD_WARRIOR_ATTACK_LOW)
        return RAST_GW_STEP_UNSUPPORTED;
    /* STEP2 is the attack pose cursor, independent of the locomotion
     * cursor. A collision belongs to the pose actually reached by the
     * native handler, not simply the next sprite in the animation. */
    oldFrame = actor->step2;
    if (oldFrame >= 9u)
    {
        /* $A019/$A73E/$A76C/$A7AF: terminal draw, no secondary
         * query (or extra body query). Sword low attack restores Y. */
        if (green)
            (void)Rastan_GreenWarriorAdvanceAttack(actor);
        else
            (void)Rastan_SwordWarriorAdvanceAttack(actor);
        ctx->lowerBodyShape = green ? 0x0105u : 0x0205u;
        return RAST_GW_STEP_UPDATED;
    }

    /* $A033/$A7C9: collision at OLD STEP2; sword jump moves Y before
     * that query. The original advances STEP2 only if it survives. */
    if (!green)
    {
        (void)Rastan_SwordWarriorAdvanceAttack(actor);
        actor->step2 = oldFrame;
    }
    result = collide(dcb, actor, ctx, true, oldFrame);
    if (result != RAST_GW_STEP_UPDATED)
        return result;
    if (green)
        (void)Rastan_GreenWarriorAdvanceAttack(actor);
    else
        actor->step2 = (uint16_t)(oldFrame + 1u);
    return RAST_GW_STEP_UPDATED;
}

RastanGroundWarriorStepResult Rastan_GroundWarriorScheduledStep(
    RastanDcbIndex dcb,
    RastanGroundWarriorSchedulerContext *ctx)
{
    RastanDcbView actor;
    RastanGroundWarriorStepResult result;
    if (ctx == 0)
        return RAST_GW_STEP_UNSUPPORTED;
    actor = Rastan_DcbRead(dcb);
    if (actor.type != 0x02u && actor.type != 0x1Eu)
        return RAST_GW_STEP_UNSUPPORTED;

    ctx->lowerBodyShape = actor.type == 2u ? 0x0109u : 0x0209u;
    ctx->airAttackFrame = 0u;
    result = run_motion(dcb, &actor, ctx);
    /* Only the released ground and combat tails enter the attack dispatcher.
     * Motion paths that draw directly have already done their own checks. */
    if (result == RAST_GW_STEP_UPDATED &&
       (actor.action1 == RAST_GROUND_WARRIOR_GROUND_MOVE ||
        actor.action1 == RAST_GROUND_WARRIOR_COMBAT_OR_DRAW ||
        (actor.type == 0x1Eu && actor.action1 == RAST_SWORD_WARRIOR_COMBAT_MACHINE)))
        result = attack_tail(dcb, &actor, ctx);

    if (result == RAST_GW_STEP_UNSUPPORTED)
        return result;
    Rastan_DcbWrite(dcb, &actor);
    if (result == RAST_GW_STEP_KILLED && ctx->killed != 0)
        ctx->killed(dcb, actor.type,
            actor.type == 0x02u ? RAST_GREEN_WARRIOR_SCORE_UNITS :
                              RAST_SWORD_WARRIOR_SCORE_UNITS, ctx->killedUser);
    else if (result == RAST_GW_STEP_OFFSCREEN && ctx->offscreen != 0)
        ctx->offscreen(dcb, actor.type, ctx->offscreenUser);
    return result;
}
