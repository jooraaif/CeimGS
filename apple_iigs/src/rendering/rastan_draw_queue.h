/*
 CeimGS - Drawing queue interface

 Types and declarations for drawing queue.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DRAW_QUEUE_H
#define RASTAN_DRAW_QUEUE_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Retail RASTAN1 shared shape submission / draw-queue ABI.
 *
 * $02:34F1 accepts:
 *   A = packed raw shape word (group in high-byte low 7 bits,
 *       FACE in bit15, local shape index in low byte)
 *   X = world X
 *   Y = world Y
 *   DP $42 = even draw-queue selector 0/2/4/6
 *
 * It clips against the current virtual camera, resolves the packed shape
 * through runtime table $03:FF63, converts world coordinates to a screen
 * address, and appends the pair to one of four bank-$03 queues.
 *
 * $02:331B drains those queues later in the frame in selector order
 * 6 -> 4 -> 2 -> 0, LIFO within each queue, and calls $03:EC96.
 * Pass146 rastan_final_shape_executor.* closes the portable execution backend
 * behind that ABI for both gameplay and END-overlay callers.
 */

enum
{
    RAST_DRAW_QUEUE_COUNT = 4u,
    RAST_DRAW_QUEUE_CAPACITY = 115u,

    RAST_DRAW_SELECTOR_0 = 0x0000u,
    RAST_DRAW_SELECTOR_2 = 0x0002u,
    RAST_DRAW_SELECTOR_4 = 0x0004u,
    RAST_DRAW_SELECTOR_6 = 0x0006u,

    RAST_DRAW_SUBMIT_ADDR = 0x34F1u,
    RAST_DRAW_DRAIN_ADDR = 0x331Bu,
    RAST_DRAW_EXECUTOR_ADDR = 0xEC96u,

    RAST_DRAW_GROUP_BASE_TABLE_ADDR = 0xFF63u,

    RAST_DRAW_Q0_COUNTER_ADDR = 0xD17Au,
    RAST_DRAW_Q0_SHAPE_ADDR = 0xD17Cu,
    RAST_DRAW_Q0_SCREEN_ADDR = 0xD262u,

    RAST_DRAW_Q1_COUNTER_ADDR = 0xD348u,
    RAST_DRAW_Q1_SHAPE_ADDR = 0xD34Au,
    RAST_DRAW_Q1_SCREEN_ADDR = 0xD430u,

    RAST_DRAW_Q2_COUNTER_ADDR = 0xD516u,
    RAST_DRAW_Q2_SHAPE_ADDR = 0xD518u,
    RAST_DRAW_Q2_SCREEN_ADDR = 0xD5FEu,

    RAST_DRAW_Q3_COUNTER_ADDR = 0xD6E4u,
    RAST_DRAW_Q3_SHAPE_ADDR = 0xD6E6u,
    RAST_DRAW_Q3_SCREEN_ADDR = 0xD7CCu
};

typedef enum RastanDrawSubmitStatus
{
    RAST_DRAW_QUEUED = 0,
    RAST_DRAW_CLIPPED,
    RAST_DRAW_INVALID_SELECTOR,
    RAST_DRAW_QUEUE_FULL
} RastanDrawSubmitStatus;

typedef struct RastanDrawEntry
{
    uint16_t compiledShapeToken;
    uint16_t screenAddress;
} RastanDrawEntry;

typedef struct RastanDrawQueues
{
    /* Shipping counters are byte offsets and advance by exactly two. */
    uint16_t countBytes[RAST_DRAW_QUEUE_COUNT];
    RastanDrawEntry entry[RAST_DRAW_QUEUE_COUNT]
                              [RAST_DRAW_QUEUE_CAPACITY];
} RastanDrawQueues;

enum
{
    RAST_DRAW_ATTRACT_CONTROL_TARGET = 0x9B95u,
    RAST_DRAW_ATTRACT_FRAME_MASK = 0x0010u,
    RAST_DRAW_ATTRACT_SCREEN_BASE = 0x6150u,
    RAST_DRAW_ATTRACT_LOCAL_SHAPE = 0x0097u
};

typedef struct RastanDrawAttractTailResult
{
    bool draw;
    uint16_t compiledShapeToken;
    uint16_t screenAddress;
} RastanDrawAttractTailResult;

typedef struct RastanDrawSubmitResult
{
    uint16_t queueSelector;
    uint16_t compiledShapeToken;
    uint16_t screenAddress;
    uint16_t screenXWithBorder;
    uint16_t screenY;
} RastanDrawSubmitResult;

typedef void (*RastanDrawExecuteFn)(
    uint16_t queueSelector,
    uint16_t compiledShapeToken,
    uint16_t screenAddress,
    uint16_t executorTableOffset,
    void *user);

void Rastan_DrawQueuesReset(RastanDrawQueues *queues);

/* Shipping DODCBS computes DP $42 as $2B39(priority) << 1. */
uint16_t Rastan_DrawSelectorForPriority(uint16_t priority);
bool Rastan_DrawSelectorIsLive(uint16_t selector);

/*
 * Portable, bounds-safe model of shipping $02:34F1.
 *
 * groupBase128 models the runtime-populated 128-word table at $03:FF63.
 * rawScreenOffset2A31 is kept raw because this pass proves its arithmetic
 * role without assigning a stronger semantic name.
 *
 * Shipping has no local queue-capacity/selector guard. The portable façade
 * reports those invalid host states rather than performing out-of-bounds C
 * writes or indirect-jumping through unrelated memory.
 */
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
    RastanDrawSubmitResult *resultOut);

/* Exact $03:EC96 arithmetic before its generated-shape address lookup. */
uint16_t Rastan_DrawExecutorTableOffset(uint16_t compiledShapeToken);

/* Exact $02:331B queue order and LIFO drain behavior. */
void Rastan_DrawDrain(
    RastanDrawQueues *queues,
    RastanDrawExecuteFn execute,
    void *user);

/*
 * Pass157 closure of the released $02:338B..$33BB tail after the four queues.
 * Pass129 proves $9D2B=$9B95 is the attract control-vector target; Pass127
 * proves DP $44 is the session-frame counter. When frame bit $0010 is clear,
 * retail executes group-0 local shape $0097 at $6150-$2A31.
 */
RastanDrawAttractTailResult Rastan_DrawAttractTail(
    uint16_t controlVectorTarget,
    uint16_t frameCounter,
    uint16_t rawScreenOffset2A31,
    const uint16_t groupBase128[128]);

#endif
