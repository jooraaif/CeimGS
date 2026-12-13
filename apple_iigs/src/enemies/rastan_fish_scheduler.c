/*
 CeimGS - Fish dispatch

 Coordinate native fish action updates and associated services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_fish_scheduler.h"

#include <string.h>

RastanCollisionBodyRecord Rastan_FishBuildCollisionBody(
    const RastanFishPose *pose)
{
    RastanCollisionBodyRecord body = {
        0, 0,
        -3, 3,
        -4, 4,
        0, 12
    };

    if (pose != 0)
    {
        body.originX = (uint16_t)pose->x;
        body.originY = (uint16_t)pose->y;
    }
    return body;
}

RastanFishScheduledResult Rastan_FishScheduledStep(
    RastanDcbIndex dcb,
    RastanFishSchedulerContext *ctx)
{
    RastanDcbView fish;
    RastanFishPose pose;
    RastanFishUpdateResult update;
    RastanCollisionInput input;
    RastanCollisionActions actions;
    RastanCollisionBodyRecord body;
    uint16_t resultWord;

    if (ctx == 0 || ctx->prepareCollisionInput == 0)
        return RAST_FISH_SCHEDULED_UNSUPPORTED;

    fish = Rastan_DcbRead(dcb);
    if (fish.type != RAST_FISH_TYPE)
        return RAST_FISH_SCHEDULED_UNSUPPORTED;

    memset(&pose, 0, sizeof(pose));
    update = Rastan_FishAdvance(&fish, &pose);

    /* $73C4 delay states jump straight to the common dispatcher tail. */
    if (update == RAST_FISH_UPDATE_DELAY)
    {
        Rastan_DcbWrite(dcb, &fish);
        return RAST_FISH_SCHEDULED_UPDATED;
    }

    /* All active phases converge at $764E: draw first, then $3FC1. */
    if (ctx->submitPose != 0)
        ctx->submitPose(dcb, &pose, &fish, ctx->poseUser);

    memset(&input, 0, sizeof(input));
    ctx->prepareCollisionInput(
        dcb, &fish, &input, ctx->collisionInputUser);
    input.targetType = fish.type;
    input.targetTimer = fish.timer;

    body = Rastan_FishBuildCollisionBody(&pose);
    resultWord = Rastan_EvaluateCollision(
        &body,
        &g_rastanDisabledSecondaryCollision,
        &input,
        &actions);

    Rastan_CollisionImportTargetWrites(dcb, &fish, &actions);

    if (ctx->consumeCollisionResult != 0)
    {
        ctx->consumeCollisionResult(
            dcb, &fish, resultWord, &actions,
            ctx->collisionResultUser);
    }

    if (Rastan_FishClassifyHit(resultWord)
        == RAST_FISH_HIT_CONVERT_TO_IMPACT) {
        /* $7671 awards score while POSX/Y still hold the anchor.
         * $7677-$7680 then install the temporary pose for $39E9. */
        Rastan_DcbWrite(dcb, &fish);
        if (ctx->awardScore != 0)
        {
            ctx->awardScore(
                dcb, Rastan_FishKillScoreUnits(), ctx->scoreUser);
        }
        fish.x = pose.x;
        fish.y = pose.y;
        Rastan_DcbWrite(dcb, &fish);
        if (ctx->destroy != 0)
            ctx->destroy(dcb, &fish, ctx->destroyUser);
        return RAST_FISH_SCHEDULED_KILLED;
    }

    Rastan_DcbWrite(dcb, &fish);
    return RAST_FISH_SCHEDULED_UPDATED;
}
