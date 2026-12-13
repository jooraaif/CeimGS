/*
 CeimGS - Dragon fire dispatch

 Native dispatch of Dragon fire objects and their attack sequence.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dragon_fire_scheduler.h"

#include <string.h>

static RastanDragonFireScheduledResult result0(
    RastanDragonFireScheduledStatus status)
{
    RastanDragonFireScheduledResult r;
    memset(&r, 0, sizeof(r));
    r.status = status;
    r.fireUpdate = RAST_DRAGON_FIRE_FRAME_ACTIVE;
    return r;
}

static void trace_addr(RastanDragonFireSchedulerContext *ctx, uint16_t a)
{
    if (ctx->trace)
        ctx->trace(a, ctx->traceUser);
}

RastanDragonFireScheduledResult Rastan_DragonFireScheduledStep(
    RastanDcbIndex dcb,
    uint16_t drawQueueSelector,
    RastanDragonFireSchedulerContext *ctx)
{
    RastanDragonFireScheduledResult r =
        result0(RAST_DRAGON_FIRE_SCHEDULED_UNSUPPORTED);
    RastanDcbView owner;
    RastanDragonPrivate *d;
    const RastanDragonFireRenderPlan *plan;
    RastanDragonFireCollisionWork work;
    uint16_t i;

    /* Missing host services are a pre-execution UNSUPPORTED condition. */
    if (!ctx || !ctx->dragon || !ctx->renderPiece || !ctx->collision || !ctx->frameTail)
        return r;

    owner = Rastan_DcbRead(dcb);
    if (owner.type != RAST_DCB_DRAGON_FIRE)
        return r;

    d = ctx->dragon;
    if ((d->trajectoryFamily & 1u) != 0u || d->trajectoryFamily >= RAST_DRAGON_FIRE_FAMILIES * 2u ||
       (d->fireGrowth & 1u) != 0u || d->fireGrowth > 0x10u){
        r.status = RAST_DRAGON_FIRE_SCHEDULED_INVALID_STATE;
        return r;
    }

    trace_addr(ctx, RAST_DRAGON_FIRE_HANDLER_ADDR);

    /* Exact $F290 private preamble. */
    d->raw12 = 8;
    d->raw14 = -64;
    d->raw16 = d->fireOriginX;
    d->raw18 = d->fireOriginY;
    d->raw1A = d->fireFace;

    /* $F2B4: EC32 is an even byte offset, not a C array index. */
    plan = Rastan_DragonFireRenderPlanForFrame(
        (uint16_t)(d->trajectoryFamily >> 1), d->fireGrowth);
    if (!plan)
    {
        r.status = RAST_DRAGON_FIRE_SCHEDULED_INVALID_STATE;
        return r;
    }

    trace_addr(ctx, RAST_DRAGON_FIRE_DRAW_HELPER_ADDR);
    for (i = 0; i < plan->pieceCount; ++i)
    {
        uint16_t shape;
        int16_t x, y;
        if (!Rastan_DragonFireRenderPiecePosition(
                d, &plan->pieces[i], &shape, &x, &y)){
            r.status = RAST_DRAGON_FIRE_SCHEDULED_INVALID_STATE;
            return r;
        }
        if (!ctx->renderPiece(
                dcb, drawQueueSelector, plan->descriptorAddress, i,
                shape, x, y, ctx->renderPieceUser)){
            r.status = RAST_DRAGON_FIRE_SCHEDULED_DRAW_ERROR;
            return r;
        }
        ++r.renderPieceCount;
    }

    /* Shipping draws the entire descriptor first, then calls $3FC1 once. */
    work = Rastan_DragonBuildFireCollisionWork(d);
    trace_addr(ctx, RAST_DRAGON_FIRE_COLLISION_ADDR);
    (void)ctx->collision(dcb, &work, ctx->collisionUser);
    ++r.collisionCalls;

    /* The ninth frame remains collision-active before lifetime completion. */
    r.fireUpdate = Rastan_DragonAdvanceFire(d);
    if (r.fireUpdate != RAST_DRAGON_FIRE_FRAME_ACTIVE)
    {
        Rastan_DcbFree(dcb);
        Rastan_DcbRawCounter6CDecrement();
        r.status = RAST_DRAGON_FIRE_SCHEDULED_FINISHED;
    }
    else
    {
        r.status = RAST_DRAGON_FIRE_SCHEDULED_UPDATED;
    }

    /* $F33F is a tail JMP to resident $33F7 on both live and freed frames. */
    trace_addr(ctx, 0x33F7u);
    ctx->frameTail(ctx->frameTailUser);
    return r;
}

