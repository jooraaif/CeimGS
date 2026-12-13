/*
 CeimGS - Breakable block dispatch

 Coordinate block updates, collision and destruction services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_breakable_block_scheduler.h"

#include <string.h>

RastanCollisionBodyRecord Rastan_BreakableBuildCollisionBody(
    const RastanDcbView *block)
{
    RastanCollisionBodyRecord body = {
        0, 0,
        -8, 7,
        -16, 15,
        0, 0
    };

    if (block != 0)
    {
        body.originX = (uint16_t)(block->xtra2 + 8u);
        body.originY = (uint16_t)(block->xtra3 + 16u);
    }
    return body;
}

bool Rastan_BreakableLiveBank6Bit15(
    uint16_t playerAction2,
    uint16_t playerX,
    uint16_t playerY,
    uint16_t blockXtra2,
    uint16_t blockXtra3)
{
    if (playerAction2 != 6u)
        return true;

    /* Literal 16-bit ADC/SBC + unsigned CMP/BCC/BCS shipping sequence. */
    if ((uint16_t)(playerX + 16u) < blockXtra2)
        return true;
    if ((uint16_t)(playerX - 20u) >= blockXtra2)
        return true;
    if ((uint16_t)(playerY + 80u) < blockXtra3)
        return true;
    if ((uint16_t)(playerY - 16u) >= blockXtra3)
        return true;

    return false;
}

static bool has_complete_live_context(const RastanBreakableSchedulerContext *ctx)
{
    return ctx != 0
        && ctx->prepareCollisionInput != 0
        && Rastan_BreakableStageStateCanMutate(ctx->stageState);
}

static bool update_flg_bit15(
    uint16_t xtra1,
    bool setBit15,
    RastanBreakableSchedulerContext *ctx)
{
    return Rastan_BreakableStageStateSetFlgBit15(
        ctx->stageState, xtra1, setBit15);
}

static bool mark_breakable_broken(
    uint16_t xtra5,
    RastanBreakableSchedulerContext *ctx)
{
    return Rastan_BreakableStageStateMarkBroken(ctx->stageState, xtra5);
}

static void submit_block_shape(
    RastanDcbIndex dcb,
    const RastanDcbView *block,
    RastanShapeId shape,
    RastanBreakableSchedulerContext *ctx)
{
    if (ctx->submitShape != 0)
    {
        ctx->submitShape(
            dcb,
            shape,
            (int16_t)(uint16_t)(block->xtra2 + 8u),
            (int16_t)(uint16_t)(block->xtra3 + 16u),
            ctx->shapeUser);
    }
}

RastanBreakableScheduledResult Rastan_BreakableScheduledStep(
    RastanDcbIndex dcb,
    RastanBreakableSchedulerContext *ctx)
{
    RastanDcbView block;

    if (ctx == 0)
        return RAST_BREAKABLE_SCHEDULED_UNSUPPORTED;

    block = Rastan_DcbRead(dcb);
    if (block.type != RAST_BREAKABLE_BLOCK_TYPE)
        return RAST_BREAKABLE_SCHEDULED_UNSUPPORTED;

    if (block.step1 == 0u)
    {
        RastanCollisionInput input;
        RastanCollisionActions actions;
        RastanCollisionBodyRecord body;
        RastanBreakableHitResult hit;
        uint16_t resultWord;
        bool bit15;

        if (!has_complete_live_context(ctx))
            return RAST_BREAKABLE_SCHEDULED_UNSUPPORTED;

        bit15 = Rastan_BreakableLiveBank6Bit15(
            ctx->playerAction2,
            ctx->playerX,
            ctx->playerY,
            block.xtra2,
            block.xtra3);
        (void)update_flg_bit15(block.xtra1, bit15, ctx);

        /* $61AA+: shape/draw first, then patch the same X/Y into $624E. */
        submit_block_shape(dcb, &block, block.xtra4, ctx);

        memset(&input, 0, sizeof(input));
        ctx->prepareCollisionInput(dcb, &block, &input, ctx->collisionInputUser);
        input.targetType = block.type;
        input.targetTimer = block.timer;

        body = Rastan_BreakableBuildCollisionBody(&block);
        resultWord = Rastan_EvaluateCollision(
            &body,
            &g_rastanDisabledSecondaryCollision,
            &input,
            &actions);

        Rastan_CollisionImportTargetWrites(dcb, &block, &actions);

        if (ctx->consumeCollisionResult != 0)
        {
            ctx->consumeCollisionResult(
                dcb, &block, resultWord, &actions,
                ctx->collisionResultUser);
        }

        if ((resultWord & RAST_COLLISION_DAMAGE_MASK) == 0u)
        {
            Rastan_DcbWrite(dcb, &block);
            return RAST_BREAKABLE_SCHEDULED_UPDATED;
        }

        /* $61DF hit path: sampled request precedes the STEP1 increments. */
        (void)Rastan_AudioSubmitSampled(
            ctx->audioServices, dcb, 0x11DAu, 0xFFFFu, 0xFF01u);

        hit = Rastan_BreakableAcceptedHit(block.step1);
        block.step1 = hit.newStep;
        Rastan_DcbWrite(dcb, &block);

        /* Then word[XTRA5] |= $00FF and bank-6 bit $8000 is cleared. */
        (void)mark_breakable_broken(block.xtra5, ctx);
        (void)update_flg_bit15(block.xtra1, false, ctx);
        return RAST_BREAKABLE_SCHEDULED_BROKEN;
    }

    {
        RastanBreakableDestructionStep advance;
        uint16_t shapeOffset;

        if (!Rastan_BreakableDestructionShapeOffset(
                block.step1, &shapeOffset)) {
            return RAST_BREAKABLE_SCHEDULED_UNSUPPORTED;
        }

        /* $6213+: old STEP selects shape, draw, then STEP += 2. */
        submit_block_shape(
            dcb,
            &block,
            (RastanShapeId)(block.xtra4 + shapeOffset),
            ctx);

        advance = Rastan_BreakableAdvanceDestruction(block.step1);
        block.step1 = advance.newStep;
        Rastan_DcbWrite(dcb, &block);

        if (advance.requestFreeDcb)
        {
            Rastan_DcbFree(dcb);
            Rastan_DcbRawCounter6CDecrement();
            return RAST_BREAKABLE_SCHEDULED_FREED;
        }

        return RAST_BREAKABLE_SCHEDULED_UPDATED;
    }
}
