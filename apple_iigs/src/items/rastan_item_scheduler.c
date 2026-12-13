/*
 CeimGS - Item dispatch

 Coordinate native item updates, collection and associated services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_item_scheduler.h"

#include <string.h>

RastanCollisionBodyRecord Rastan_ItemBuildCollisionBody(
    const RastanDcbView *item)
{
    RastanCollisionBodyRecord body = {
        0, 0,
        -7, 7,
        -14, 0,
        0, 0
    };

    if (item != 0)
    {
        body.originX = (uint16_t)item->x;
        body.originY = (uint16_t)item->y;
    }
    return body;
}

int Rastan_ItemShapeForAction1(uint16_t action1, uint16_t *shapeOut)
{
    uint16_t index;

    if ((action1 & 1u) != 0u || action1 > 0x003Eu)
        return 0;

    index = (uint16_t)(action1 >> 1);
    if (shapeOut != 0)
        *shapeOut = g_rastanItemDropTable[index].shape;
    return 1;
}

static void call_audio_service(RastanDcbIndex dcb,
                               RastanItemSchedulerContext *ctx,
                               uint32_t address,
                               uint16_t a,
                               uint16_t x,
                               uint16_t y)
{
    (void)Rastan_AudioSubmitRetailService(
        ctx->audioServices, dcb, address, a, x, y);
}

RastanItemScheduledResult Rastan_ItemScheduledStep(
    RastanDcbIndex dcb,
    RastanItemSchedulerContext *ctx)
{
    RastanDcbView item;
    RastanCollisionBodyRecord body;
    RastanCollisionInput input;
    RastanCollisionActions collisionActions;
    RastanItemPickupPlan plan;
    RastanItemEffectActions effectActions;
    uint16_t resultWord;
    uint16_t shape;

    if (ctx == 0 || ctx->state == 0 || ctx->prepareCollisionInput == 0)
        return RAST_ITEM_SCHEDULED_UNSUPPORTED;

    item = Rastan_DcbRead(dcb);
    if (item.type != RAST_RANDOM_ITEM_TYPE)
        return RAST_ITEM_SCHEDULED_UNSUPPORTED;

    /* $3A13: DEC STEP1, store immediately, zero expires before all other work. */
    item.step1 = (uint16_t)(item.step1 - 1u);
    Rastan_DcbWrite(dcb, &item);
    if (item.step1 == 0u)
    {
        Rastan_DcbFree(dcb);
        Rastan_DcbRawCounter6CDecrement();
        return RAST_ITEM_SCHEDULED_EXPIRED;
    }

    if (!Rastan_ItemShapeForAction1(item.action1, &shape))
    {
        Rastan_DcbWrite(dcb, &item);
        return RAST_ITEM_SCHEDULED_UNSUPPORTED;
    }

    /* Blinking controls visibility only: the collision transaction below
     * still runs on the intervening updates when no item sprite is drawn. */
    /* LSR of the decremented countdown: odd updates draw, even updates do not. */
    if ((item.step1 & 1u) != 0u && ctx->submitShape != 0)
    {
        ctx->submitShape(dcb, shape, item.x, item.y, &item, ctx->shapeUser);
    }

    memset(&input, 0, sizeof(input));
    ctx->prepareCollisionInput(dcb, &item, &input, ctx->collisionInputUser);
    input.targetType = item.type;
    input.targetTimer = item.timer;

    /* Drops share the melee collision service with enemies, but their
     * body descriptor has zero contact damage. The common service can
     * publish an impact effect before the collection-specific gate. */
    body = Rastan_ItemBuildCollisionBody(&item);
    resultWord = Rastan_EvaluateCollision(
        &body,
        &g_rastanDisabledSecondaryCollision,
        &input,
        &collisionActions);

    Rastan_CollisionImportTargetWrites(dcb, &item, &collisionActions);

    if (ctx->consumeCollisionResult != 0)
    {
        ctx->consumeCollisionResult(
            dcb, &item, resultWord, &collisionActions,
            ctx->collisionResultUser);
    }

    /* $3A49 tests only BIT #$2000. Attack-only hits do not collect the item. */
    if ((resultWord & RAST_COLLISION_BODY_OVERLAP) == 0u)
    {
        Rastan_DcbWrite(dcb, &item);
        return RAST_ITEM_SCHEDULED_UPDATED;
    }

    if (!Rastan_BuildItemPickupPlan(item.action1, ctx->currentScore, &plan))
    {
        Rastan_DcbWrite(dcb, &item);
        return RAST_ITEM_SCHEDULED_UNSUPPORTED;
    }

    /* Collection eligibility is not identical to geometric overlap.
     * An effect may reject the pickup; in that case preserve the object
     * and its remaining lifetime rather than consume it unconditionally. */
    if (!Rastan_ApplyItemPickupPlan(&plan, ctx->state, &effectActions))
    {
        /* $3AD9/$3AFE reject via JMP $33F7: item remains live. */
        Rastan_DcbWrite(dcb, &item);
        return RAST_ITEM_SCHEDULED_COLLECTION_REJECTED;
    }

    /* $3AC0/$3AE0/$3B0A/$3B37/$3B8A-$3BAC publish native
     * state before resident HUD and sampled death services. */
    if (ctx->publishEffect != 0)
        ctx->publishEffect(ctx->state, ctx->publishEffectUser);

    if (effectActions.residentHelperAddress != 0u
        && ctx->callResidentHelper != 0) {
        ctx->callResidentHelper(effectActions.residentHelperAddress,
                                ctx->state, ctx->helperUser);
    }

    if (effectActions.requestPoisonDeathService != 0u)
    {
        call_audio_service(dcb, ctx,
                         RAST_ITEM_SERVICE_GENERIC,
                         RAST_ITEM_POISON_DEATH_A,
                         RAST_ITEM_POISON_DEATH_X,
                         RAST_ITEM_POISON_DEATH_Y);
    }

    /* Both award tails call $3498 after the item-specific state/helper work. */
    if (ctx->awardScore != 0)
        ctx->awardScore(plan.nominalScore, ctx->state, ctx->scoreUser);

    if (effectActions.tail == RAST_ITEM_EFFECT_TAIL_POISON)
    {
        call_audio_service(dcb, ctx,
                         RAST_ITEM_SERVICE_GENERIC,
                         RAST_ITEM_POISON_FEEDBACK_A,
                         RAST_ITEM_POISON_FEEDBACK_X,
                         RAST_ITEM_POISON_FEEDBACK_Y);
    }
    else
    {
        call_audio_service(dcb, ctx,
                         RAST_ITEM_SERVICE_NORMAL_PICKUP,
                         RAST_ITEM_NORMAL_FEEDBACK_A,
                         RAST_ITEM_NORMAL_FEEDBACK_X,
                         RAST_ITEM_NORMAL_FEEDBACK_Y);
    }

    Rastan_DcbWrite(dcb, &item);
    Rastan_DcbFree(dcb);
    Rastan_DcbRawCounter6CDecrement();
    return RAST_ITEM_SCHEDULED_COLLECTED;
}
