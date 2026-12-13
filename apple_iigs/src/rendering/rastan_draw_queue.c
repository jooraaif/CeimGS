/*
 CeimGS - Drawing queue

 Reconstruct native shape drawing requests and queue processing.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_draw_queue.h"

#include <stddef.h>
#include <string.h>

static int selector_index(uint16_t selector)
{
    if ((selector & 1u) != 0u || selector > RAST_DRAW_SELECTOR_6)
        return -1;
    return (int)(selector >> 1);
}

void Rastan_DrawQueuesReset(RastanDrawQueues *queues)
{
    if (queues != NULL)
        memset(queues, 0, sizeof(*queues));
}

uint16_t Rastan_DrawSelectorForPriority(uint16_t priority)
{
    return (uint16_t)(priority << 1);
}

bool Rastan_DrawSelectorIsLive(uint16_t selector)
{
    return selector_index(selector) >= 0;
}

RastanDrawSubmitStatus Rastan_DrawSubmit(
    RastanDrawQueues *queues,
    const uint16_t groupBase128[128],
    uint16_t rawShape,
    uint16_t worldX,
    uint16_t worldY,
    uint16_t virtualX,
    uint16_t virtualY,
    uint16_t rawScreenOffset2A31,
    uint16_t queueSelector,
    RastanDrawSubmitResult *resultOut)
{
    RastanDrawSubmitResult result;
    uint16_t screenY;
    uint16_t dx;
    uint16_t screenXWithBorder;
    uint16_t group;
    uint16_t local;
    uint16_t token;
    uint16_t screenAddress;
    uint16_t countBytes;
    unsigned entryIndex;
    int qi;

    memset(&result, 0, sizeof(result));
    result.queueSelector = queueSelector;

    qi = selector_index(queueSelector);
    if (qi < 0 || queues == NULL || groupBase128 == NULL)
    {
        if (resultOut != NULL)
            *resultOut = result;
        return RAST_DRAW_INVALID_SELECTOR;
    }

    /*
     * $34F1 performs all arithmetic in 16 bits.  A wrapped negative
     * horizontal delta in $FFF1..$FFFF is the retail left-edge live band.
     */
    screenY = (uint16_t)((uint16_t)(worldY + 24u) - virtualY);
    if (screenY >= 200u)
    {
        result.screenY = screenY;
        if (resultOut != NULL)
            *resultOut = result;
        return RAST_DRAW_CLIPPED;
    }

    dx = (uint16_t)(worldX - virtualX);
    if (dx > 143u && dx < 0xFFF1u)
    {
        result.screenY = screenY;
        if (resultOut != NULL)
            *resultOut = result;
        return RAST_DRAW_CLIPPED;
    }

    screenXWithBorder = (uint16_t)(dx + 16u);
    screenAddress = (uint16_t)(
        (uint16_t)(0x2000u + (uint16_t)(screenY * 0x00A0u)) +
        screenXWithBorder - rawScreenOffset2A31);

    /* Shape IDs encode a group, local index and facing in one word.
     * Resolve the group base without losing the high-bit facing selector. */
    group = (uint16_t)((rawShape >> 8) & 0x007Fu);
    local = (uint16_t)(rawShape & 0x80FFu);
    token = (uint16_t)(local + groupBase128[group]);

    result.compiledShapeToken = token;
    result.screenAddress = screenAddress;
    result.screenXWithBorder = screenXWithBorder;
    result.screenY = screenY;

    countBytes = queues->countBytes[qi];
    entryIndex = (unsigned)(countBytes >> 1);
    if ((countBytes & 1u) != 0u || entryIndex >= RAST_DRAW_QUEUE_CAPACITY)
    {
        if (resultOut != NULL)
            *resultOut = result;
        return RAST_DRAW_QUEUE_FULL;
    }

    queues->entry[qi][entryIndex].compiledShapeToken = token;
    queues->entry[qi][entryIndex].screenAddress = screenAddress;
    queues->countBytes[qi] = (uint16_t)(countBytes + 2u);

    if (resultOut != NULL)
        *resultOut = result;
    return RAST_DRAW_QUEUED;
}

/* Convert the compact token to the original four-byte code-pointer table
 * offset. The face bit selects the alternate table region via carry. */
uint16_t Rastan_DrawExecutorTableOffset(uint16_t compiledShapeToken)
{
    const bool faceCarry = (compiledShapeToken & 0x8000u) != 0u;
    uint16_t a = (uint16_t)(compiledShapeToken << 1);

    if (faceCarry)
        a = (uint16_t)(a + 0x03E9u);
    return (uint16_t)(a << 1);
}

void Rastan_DrawDrain(
    RastanDrawQueues *queues,
    RastanDrawExecuteFn execute,
    void *user)
{
    static const uint16_t selector[RAST_DRAW_QUEUE_COUNT] = {
        RAST_DRAW_SELECTOR_0,
        RAST_DRAW_SELECTOR_2,
        RAST_DRAW_SELECTOR_4,
        RAST_DRAW_SELECTOR_6
    };
    int qi;

    if (queues == NULL)
        return;

    /* Draw in descending selector order, last submission first within each
     * queue. Changing this to FIFO changes overlap/layering of sprites. */
    for (qi = (int)RAST_DRAW_QUEUE_COUNT - 1; qi >= 0; --qi)
    {
        while (queues->countBytes[qi] >= 2u)
        {
            unsigned index;
            RastanDrawEntry e;

            queues->countBytes[qi] = (uint16_t)(queues->countBytes[qi] - 2u);
            index = (unsigned)(queues->countBytes[qi] >> 1);
            if (index >= RAST_DRAW_QUEUE_CAPACITY)
                continue;
            e = queues->entry[qi][index];
            if (execute != NULL)
            {
                execute(selector[qi], e.compiledShapeToken, e.screenAddress,
                        Rastan_DrawExecutorTableOffset(e.compiledShapeToken),
                        user);
            }
        }
        /* A malformed odd host counter cannot exist in retail; contain it. */
        queues->countBytes[qi] = 0u;
    }
}

RastanDrawAttractTailResult Rastan_DrawAttractTail(
    uint16_t controlVectorTarget,
    uint16_t frameCounter,
    uint16_t rawScreenOffset2A31,
    const uint16_t groupBase128[128])
{
    RastanDrawAttractTailResult out;
    memset(&out, 0, sizeof(out));

    if (controlVectorTarget != RAST_DRAW_ATTRACT_CONTROL_TARGET ||
        (frameCounter & RAST_DRAW_ATTRACT_FRAME_MASK) != 0u ||
        groupBase128 == NULL)
        return out;

    out.draw = true;
    out.compiledShapeToken = (uint16_t)(
        groupBase128[0] + RAST_DRAW_ATTRACT_LOCAL_SHAPE);
    out.screenAddress = (uint16_t)(
        RAST_DRAW_ATTRACT_SCREEN_BASE - rawScreenOffset2A31);
    return out;
}
