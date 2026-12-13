/*
 CeimGS - Scheduled collision services

 Bind native collision processing to scheduled object updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_scheduled_collision.h"

#include "rastan_resident_mechanism_runtime.h"
#include "../hazards/rastan_flame_ice_runtime.h"
#include "../hazards/rastan_rock_runtime.h"

#include <string.h>

static bool evaluate(
    RastanDcbIndex dcb,
    RastanDcbView *v,
    const RastanCollisionBodyRecord *body,
    RastanScheduledCollisionContext *ctx)
{
    RastanCollisionInput input;
    RastanCollisionActions actions;
    uint16_t result;

    if (ctx == 0)
        return false;

    if (ctx->collisionSharedState != 0)
    {
        if (!Rastan_BuildCollisionInput(ctx->collisionSharedState, &input))
            return false;
    }
    else
    {
        memset(&input, 0, sizeof(input));
        if (ctx->prepareCollisionInput == 0
            || !ctx->prepareCollisionInput(
                dcb, v->type, v, &input, ctx->collisionInputUser))
            return false;
    }

    input.fireSwordSnapshotState = ctx->fireSwordSnapshotState;

    /*
     * Target-local fields consumed by $3FC1 come from the live DCB, not from
     * a caller-maintained duplicate.
     */
    input.targetType = v->type;
    input.targetTimer = v->timer;

    result = Rastan_EvaluateCollision(
        body,
        &g_rastanDisabledSecondaryCollision,
        &input,
        &actions);

    /* Preserve $3FC1 live writes before the remaining native motion. */
    Rastan_CollisionImportTargetWrites(dcb, v, &actions);

    if (ctx->consumeCollisionResult != 0)
    {
        ctx->consumeCollisionResult(
            dcb, v->type, result, &actions, ctx->collisionResultUser);
    }

    return true;
}


typedef struct RockEventBridge
{
    RastanDcbIndex dcb;
    RastanDcbView *view;
    RastanScheduledCollisionContext *ctx;
} RockEventBridge;

static void bridge_rock_event(void *opaque)
{
    RockEventBridge *bridge = (RockEventBridge *)opaque;
    if (bridge == 0 || bridge->ctx == 0)
        return;

    if (bridge->ctx->viewEventServices != 0)
    {
        (void)Rastan_DcbViewEventEmitRock(
            bridge->dcb, bridge->view, bridge->ctx->viewEventServices);
        return;
    }

    if (bridge->ctx->rockEvent != 0)
        bridge->ctx->rockEvent(bridge->dcb, bridge->ctx->rockEventUser);
}

static RastanScheduledStepResult step_rock_emitter(
    RastanDcbIndex dcb,
    RastanDcbView *v,
    RastanScheduledCollisionContext *ctx)
{
    RastanDcbIndex child;
    RastanDcbView childView;

    (void)dcb;
    (void)ctx;

    if (!Rastan_RockEmitterAdvance(v))
        return RAST_SCHEDULED_UPDATED;

    child = Rastan_DcbAlloc(RAST_DCB_SCRIPTED_ROCK, v->x, v->y);
    if (child != RASTAN_DCB_INVALID_INDEX)
    {
        childView = Rastan_DcbRead(child);
        Rastan_RockEmitterInitChild(v, &childView);
        Rastan_DcbWrite(child, &childView);
    }

    return RAST_SCHEDULED_UPDATED;
}

static RastanScheduledStepResult step_scripted_rock(
    RastanDcbIndex dcb,
    RastanDcbView *v,
    RastanScheduledCollisionContext *ctx)
{
    RastanCollisionBodyRecord body;
    RastanRockStepResult motionResult;
    RastanShapeId shape;
    RockEventBridge bridge;
    bool collisionRan;

    /*
     * Shipping order is fixed by the live addresses:
     *   $6490 animation
     *   render/body setup + $3FC1 at $64BA
     *   script/motion interpreter begins at $64C6
     *
     * Therefore draw/collision origin is PRE-MOVE, while the script record
     * loaded at $64C6+ still moves on this same update.
     */
    /* $6493 saves OLD STEP1 in Y; $64A3 selects the shape using Y
     * after the increment/mask has already been published. */
    shape = Rastan_ScriptedRockShape(v);
    Rastan_ScriptedRockAdvanceAnimation(v);

    if (ctx != 0 && ctx->submitShape != 0)
    {
        ctx->submitShape(shape, v->x, v->y, ctx->shapeUser);
    }

    body.originX = (uint16_t)v->x;
    body.originY = (uint16_t)v->y;
    body.bodyLeft = g_rastanRockCollisionBox.left;
    body.bodyRight = g_rastanRockCollisionBox.right;
    body.bodyTop = g_rastanRockCollisionBox.top;
    body.bodyBottom = g_rastanRockCollisionBox.bottom;
    body.secondaryDamage = g_rastanRockCollisionBox.raw0C;
    body.contactDamage = g_rastanRockCollisionBox.raw0E;

    collisionRan = evaluate(dcb, v, &body, ctx);

    bridge.dcb = dcb;
    bridge.view = v;
    bridge.ctx = ctx;
    motionResult = Rastan_ScriptedRockAdvanceMotion(
        v, bridge_rock_event, &bridge);

    if (motionResult == RAST_ROCK_STEP_FREED)
    {
        /* Released $02:652B/$652E: deactivate this scripted rock and
         * decrement DP $6C exactly once. Rastan_DcbFree writes only TYPE.
         * T.03b operator trace showed expired $14 rocks leaking $6C. */
        Rastan_DcbWrite(dcb, v);
        Rastan_DcbFree(dcb);
        Rastan_DcbRawCounter6CDecrement();
        v->type = 0xFFFFu;
    }

    return collisionRan
        ? RAST_SCHEDULED_UPDATED_COLLISION
        : RAST_SCHEDULED_UPDATED;
}

static RastanScheduledStepResult step_pulsing_flame(
    RastanDcbIndex dcb,
    RastanDcbView *v,
    RastanScheduledCollisionContext *ctx)
{
    RastanPulsingFlamePose pose;
    RastanCollisionBodyRecord body;
    uint16_t rngWord = 0;

    /*
     * Shipping consumes RNG only when state $00 with STEP1==0 selects a new
     * target. Passing an unused value in other states has no effect.
     */
    if ((v->action1 == 0u || v->action1 == 4u) && v->step1 == 0u)
    {
        if (ctx == 0 || ctx->rng == 0)
            return RAST_SCHEDULED_UNSUPPORTED;
        rngWord = ctx->rng(ctx->rngUser);
    }

    pose = Rastan_PulsingFlameAdvance(v, rngWord);

    if (ctx != 0 && ctx->submitShape != 0)
    {
        ctx->submitShape(
            pose.shape, pose.x, pose.y, ctx->shapeUser);
    }

    /*
     * Shipping work record $70E2:
     *   x,y dynamic
     *   -3,+3,-4,+12
     *   +$0C=0
     *   +$0E=12
     */
    body.originX = (uint16_t)pose.x;
    body.originY = (uint16_t)pose.y;
    body.bodyLeft = -3;
    body.bodyRight = 3;
    body.bodyTop = -4;
    body.bodyBottom = 12;
    body.secondaryDamage = 0;
    body.contactDamage = pose.damage;

    if (evaluate(dcb, v, &body, ctx))
        return RAST_SCHEDULED_UPDATED_COLLISION;

    return RAST_SCHEDULED_UPDATED;
}

static RastanScheduledStepResult step_flame_burst(
    RastanDcbIndex dcb,
    RastanDcbView *v,
    RastanScheduledCollisionContext *ctx)
{
    RastanFlameBurstPhase phase =
        Rastan_FlameBurstAdvance(v);

    if (!phase.active)
        return RAST_SCHEDULED_UPDATED;

    /* Released $7CB2..$7CDD, descriptor bank $7D23: shape/X pairs.
     * The timed hazard is visible as well as collision-active. Both layers
     * precede collision; Y remains the trap origin and FACE selects offsets. */
    if (ctx != 0 && ctx->submitShape != 0)
    {
        static const uint16_t shapes[7][2] = {
            {0x1600u,0u},{0x1601u,0u},{0x1602u,0x1603u},
            {0x1604u,0x1605u},{0x1606u,0u},{0x1607u,0u},{0x1608u,0u}
        };
        static const int16_t left[7][2] = {
            {0,0},{-16,0},{0,-32},{-16,-48},{-32,0},{-48,0},{-48,0}
        };
        for (unsigned i = 0u; i < 2u && shapes[phase.phase][i] != 0u; ++i)
        {
            int16_t dx = left[phase.phase][i];
            if ((v->face & 0x8000u) != 0u)
                dx = (int16_t)-dx;
            ctx->submitShape((uint16_t)(shapes[phase.phase][i] | v->face),
                (int16_t)(v->x + dx), v->y, ctx->shapeUser);
        }
    }

    /*
     * Type $68 already exposes the exact shipping dynamic body record fields:
     * x0/x1/y0/y1 and +$0C/+ $0E damage words.
     */
    {
        RastanCollisionBodyRecord body;

        body.originX = (uint16_t)v->x;
        body.originY = (uint16_t)v->y;
        body.bodyLeft = phase.x0;
        body.bodyRight = phase.x1;
        body.bodyTop = phase.y0;
        body.bodyBottom = phase.y1;
        body.secondaryDamage = phase.damage0C;
        body.contactDamage = phase.damage0E;

        if (evaluate(dcb, v, &body, ctx))
            return RAST_SCHEDULED_UPDATED_COLLISION;
    }

    return RAST_SCHEDULED_UPDATED;
}



static RastanScheduledStepResult step_ice_emitter(
    RastanDcbIndex dcb,
    RastanDcbView *v,
    RastanScheduledCollisionContext *ctx)
{
    (void)dcb;
    uint16_t rngWord;
    RastanDcbIndex child;
    RastanDcbView childView;

    /*
     * Shipping $80E1 spawns only on the 0 -> $FFFF signed crossing.
     * If that update needs RNG but no provider exists, leave the DCB untouched
     * so the common router can report an explicit unbound integration boundary.
     */
    if (v->step1 == 0u && (ctx == 0 || ctx->rng == 0))
        return RAST_SCHEDULED_UNSUPPORTED;

    if (!Rastan_IceEmitterAdvance(v))
        return RAST_SCHEDULED_UPDATED;

    rngWord = ctx->rng(ctx->rngUser);
    child = Rastan_DcbAlloc(
        RAST_ICICLE_TYPE,
        Rastan_IceSpawnX(rngWord),
        (int16_t)0x02A0);

    if (child != RASTAN_DCB_INVALID_INDEX)
    {
        childView = Rastan_DcbRead(child);
        childView.timer = 0x7FFFu;
        Rastan_DcbWrite(child, &childView);
    }

    return RAST_SCHEDULED_UPDATED;
}

static RastanScheduledStepResult step_icicle(
    RastanDcbIndex dcb,
    RastanDcbView *v,
    RastanScheduledCollisionContext *ctx)
{
    if (v->action1 == 0u)
    {
        RastanCollisionBodyRecord body;
        const int16_t drawX = v->x;
        const int16_t drawY = v->y;
        RastanIcicleStepResult step;

        /*
         * Shipping $8114 patches X-side body record $8166 with PRE-MOVE X/Y,
         * draws $170E, then advances DCB Y by +8, then calls $3FC1.
         *
         * $8166 exact words:
         *   originX,originY,-2,+2,0,+16,0,4
         */
        if (ctx != 0 && ctx->submitShape != 0)
            ctx->submitShape(0x170Eu, drawX, drawY, ctx->shapeUser);

        body.originX = (uint16_t)drawX;
        body.originY = (uint16_t)drawY;
        body.bodyLeft = -2;
        body.bodyRight = 2;
        body.bodyTop = 0;
        body.bodyBottom = 16;
        body.secondaryDamage = 0;
        body.contactDamage = 4;

        step = Rastan_IcicleAdvanceFall(v);

        /*
         * Pass148: shipping $8142 calls $4575 after Y reaches $0380 and,
         * when allowed, requests wave SFX A=$7024 X=$C0C0 Y=$8001.
         * The transition update then still executes $3FC1 using PRE-MOVE body data.
         */
        if (step == RAST_ICICLE_ENTERED_SHATTER
            && ctx != 0 && ctx->viewEventServices != 0) {
            (void)Rastan_DcbViewEventEmitIcicle(
                dcb, v, ctx->viewEventServices);
        }

        if (evaluate(dcb, v, &body, ctx))
            return RAST_SCHEDULED_UPDATED_COLLISION;

        return RAST_SCHEDULED_UPDATED;
    }

    if (v->action1 == 2u)
    {
        RastanShapeId shape =
            Rastan_IcicleCurrentShatterShape(v);
        RastanIcicleStepResult step;

        /*
         * Shipping $8176 draws the shatter at X = DCB POSX and fixed
         * Y = $0380, not at the mutable DCB POSY.
         */
        if (ctx != 0 && ctx->submitShape != 0)
            ctx->submitShape(shape, v->x, 0x0380, ctx->shapeUser);

        step = Rastan_IcicleAdvanceShatter(v);
        if (step == RAST_ICICLE_FREE)
        {
            /* Released $02:819E: terminal icicle free also owns DEC $6C.
             * Keep the existing terminal return (no generic resurrection). */
            Rastan_DcbWrite(dcb, v);
            Rastan_DcbFree(dcb);
            Rastan_DcbRawCounter6CDecrement();
            return RAST_SCHEDULED_UPDATED;
        }

        return RAST_SCHEDULED_UPDATED;
    }

    return RAST_SCHEDULED_UNSUPPORTED;
}

RastanScheduledStepResult Rastan_ScheduledHazardStep(
    RastanDcbIndex dcb,
    RastanScheduledCollisionContext *context)
{
    RastanDcbView v = Rastan_DcbRead(dcb);
    RastanScheduledStepResult result;

    switch (v.type)
    {
    case 0x12u:
        result = step_rock_emitter(dcb, &v, context);
        break;

    case 0x14u:
        result = step_scripted_rock(dcb, &v, context);
        if (v.type == 0xFFFFu)
            return result;
        break;

    case 0x3Cu:
        result = step_pulsing_flame(dcb, &v, context);
        break;

    case 0x68u:
        result = step_flame_burst(dcb, &v, context);
        break;

    case 0x76u:
        result = step_ice_emitter(dcb, &v, context);
        break;

    case 0x78u:
        result = step_icicle(dcb, &v, context);
        /*
         * step_icicle writes/frees directly on the terminal shatter frame.
         * Avoid resurrecting the slot with the generic writeback below.
         */
        if (v.action1 == 2u && v.step1 >= 6u)
            return result;
        break;

    default:
        return RAST_SCHEDULED_UNSUPPORTED;
    }

    Rastan_DcbWrite(dcb, &v);
    return result;
}
