/*
 CeimGS - Cloud effect dispatch

 Coordinate native cloud effect updates and drawing.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_cloud_scheduler.h"

#include <string.h>

RastanCollisionBodyRecord Rastan_CloudBuildCollisionBody(
    const RastanDcbView *cloud,
    uint16_t oldStep1)
{
    RastanCollisionBodyRecord body =
    {
        0, 0,
        0, 16,
        0, 64,
        0, RAST_CLOUD_DAMAGE
    };

    if (cloud != 0)
    {
        body.originX = (uint16_t)cloud->x;
        body.originY = (uint16_t)((uint16_t)cloud->y + oldStep1);
    }
    return body;
}

RastanCloudScheduledResult Rastan_CloudScheduledStep(
    RastanDcbIndex dcb,
    RastanCloudSchedulerContext *ctx)
{
    RastanDcbView cloud;
    RastanCloudDrawList draw;
    RastanCloudUpdateResult update;
    RastanCollisionInput input;
    RastanCollisionActions actions;
    RastanCollisionBodyRecord body;
    uint16_t oldAction;
    uint16_t oldStep;
    uint16_t rngWord = 0u;
    uint16_t resultWord;

    if (ctx == 0 || ctx->prepareCollisionInput == 0)
        return RAST_CLOUD_SCHEDULED_UNSUPPORTED;

    cloud = Rastan_DcbRead(dcb);
    if (cloud.type != RAST_CLOUD_TYPE)
        return RAST_CLOUD_SCHEDULED_UNSUPPORTED;

    oldAction = cloud.action1;
    oldStep = cloud.step1;
    if (oldAction != 0u && oldAction != 2u
        && oldAction != 4u && oldAction != 6u)
        return RAST_CLOUD_SCHEDULED_UNSUPPORTED;

    if (oldAction == 0u)
    {
        if (ctx->rng == 0)
            return RAST_CLOUD_SCHEDULED_UNSUPPORTED;
        rngWord = ctx->rng(ctx->rngUser);
    }

    update = Rastan_CloudUpdate(
        &cloud, rngWord, ctx->scrollX, ctx->scrollY, &draw);

    /* Shipping draw JSRs precede the post-draw state/collision tail. */
    if (draw.count != 0u && ctx->submitDraw != 0)
        ctx->submitDraw(dcb, &draw, ctx->drawUser);

    if (update.transitionSound)
    {
        (void)Rastan_AudioSubmitSampled(
            ctx->audioServices, dcb, 0x105Cu, 0xFFFFu, 0xFF04u);
    }

    if (update.collisionActive)
    {
        memset(&input, 0, sizeof(input));
        ctx->prepareCollisionInput(
            dcb, &cloud, &input, ctx->collisionInputUser);
        input.targetType = cloud.type;
        input.targetTimer = cloud.timer;

        /* $7AD5 retains POSY + old STEP1 even after STEP1 += 10/reset. */
        body = Rastan_CloudBuildCollisionBody(&cloud, oldStep);
        resultWord = Rastan_EvaluateCollision(
            &body,
            &g_rastanDisabledSecondaryCollision,
            &input,
            &actions);

        Rastan_CollisionImportTargetWrites(dcb, &cloud, &actions);

        if (ctx->consumeCollisionResult != 0)
        {
            ctx->consumeCollisionResult(
                dcb, &cloud, resultWord, &actions,
                ctx->collisionResultUser);
        }
    }

    Rastan_DcbWrite(dcb, &cloud);
    return RAST_CLOUD_SCHEDULED_UPDATED;
}
