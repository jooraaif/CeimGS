/*
 CeimGS - Frame shape rendering interface

 Types and declarations for frame shape rendering.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_FRAME_SHAPES_H
#define RASTAN_FRAME_SHAPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rastan_draw_queue.h"
#include "rastan_shape_executor.h"

/*
 * Typed composition of the already-proven retail frame render path:
 *   RASTAN1 $02:331B DRAWDCBS
 *       -> Pass48 queue drains
 *       -> Pass157 attract-only direct tail
 *       -> RASTAN2 $03:EC96 generated-shape executor
 *   RASTAN2 $03:ECCD RESTORE
 *
 * Pass48 owns queue order/LIFO. Pass157 owns the $338B..$33BB tail. Pass146
 * owns generated execution and threaded undo. This layer adds no new pixel
 * semantics; it removes the host-only glue between those proven owners.
 */
typedef enum RastanFrameShapesStatus
{
    RASTAN_FRAME_SHAPES_OK = 0,
    RASTAN_FRAME_SHAPES_BAD_ARGUMENT,
    RASTAN_FRAME_SHAPES_RESOLVE_FAILED,
    RASTAN_FRAME_SHAPES_EXEC_FAILED,
    RASTAN_FRAME_SHAPES_RESTORE_FAILED
} RastanFrameShapesStatus;

typedef struct RastanFrameShapesState
{
    RastanDrawQueues *queues;
    const RastanShapeInitTables *tables;
    const RastanShapeCodeBuffer *code;
    RastanRestoreStackState *restoreState;
    RastanShapeExecMemory *memory;
    /* Optional read-only host scene capture; never advances retail state. */
    void (*captureQueues)(const RastanDrawQueues *, uint16_t, void *);
    void *captureUser;

    /* Live external words consumed by the Pass157 renderer tail. */
    uint16_t controlVectorTarget; /* $02:9D2B, Pass129 */
    uint16_t frameCounter;        /* DP $44, Pass127 */

    /* Host-visible CPU-stack values used only for the exact EC96/ECCD save/
     * restore contracts. Retail invokes every queued EC96 call from the same
     * $331B loop depth; ECCD is a separate frame-level JSL. */
    uint16_t executorCallerCpuSp;
    uint16_t restoreCallerCpuSp;

    /* Pass274 integration: when non-NULL, RESTORE drains the exact shared
     * Pass147 mixed thread (generated shapes + custom $03:9B4C rope records).
     * NULL preserves the historical generated-only focused-test path. */
    const uint8_t *mixedRestoreBank03;
    size_t mixedRestoreBank03Size;

    /* Last operation diagnostics; never used to invent retail control flow. */
    RastanShapeExecStatus lastExecStatus;
    uint32_t executedShapeCount;
    uint32_t restoredRecordCount;
    uint32_t restoredGeneratedRecordCount;
    uint32_t restoredRopeRecordCount;
} RastanFrameShapesState;

bool Rastan_FrameShapesStateIsReady(const RastanFrameShapesState *state);

/* Exact $02:331B: Pass48 queues followed by the Pass157 attract-only tail. */
RastanFrameShapesStatus Rastan_FrameShapesDraw(
    RastanFrameShapesState *state,
    uint16_t rawScreenOffset2A31);

/* Exact $03:ECCD undo drain using the current raw $02:2A31 word. With
 * mixedRestoreBank03 set this is the Pass147 two-producer shared RESTORE
 * thread; otherwise it preserves the Pass146 generated-only path. */
RastanFrameShapesStatus Rastan_FrameShapesRestore(
    RastanFrameShapesState *state,
    uint16_t rawScreenOffset2A31);

#endif

