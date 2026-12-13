/*
 CeimGS - Frame shape rendering

 Coordinate native shape drawing and frame restoration state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_frame_shapes.h"
#include "hazards/rastan_swinging_rope_renderer.h"

#include <stddef.h>

typedef struct DrawBridge
{
    RastanFrameShapesState *state;
    RastanFrameShapesStatus status;
} DrawBridge;

bool Rastan_FrameShapesStateIsReady(const RastanFrameShapesState *state)
{
    return state != NULL
        && state->queues != NULL
        && state->tables != NULL
        && state->code != NULL
        && state->restoreState != NULL
        && state->memory != NULL
        && state->memory->screen != NULL
        && state->memory->screenSize >= RAST_SHAPE_SCREEN_BYTES
        && state->memory->stack != NULL
        && state->memory->stackSize >= RAST_SHAPE_STACK_BYTES;
}

static void execute_one(
    DrawBridge *bridge,
    uint16_t compiledShapeToken,
    uint16_t screenAddress)
{
    RastanFrameShapesState *state;
    RastanShapeExecResult result;
    uint32_t codeAddress;

    if (bridge == NULL || bridge->status != RASTAN_FRAME_SHAPES_OK)
        return;
    state = bridge->state;

    if (!Rastan_ShapeResolveCompiledCode(
            state->tables, compiledShapeToken, &codeAddress)) {
        bridge->status = RASTAN_FRAME_SHAPES_RESOLVE_FAILED;
        return;
    }

    state->lastExecStatus = Rastan_ShapeExecuteGenerated(
        state->code,
        codeAddress,
        screenAddress,
        state->executorCallerCpuSp,
        state->restoreState,
        state->memory,
        &result);
    if (state->lastExecStatus != RAST_SHAPE_EXEC_OK)
    {
        bridge->status = RASTAN_FRAME_SHAPES_EXEC_FAILED;
        return;
    }
    ++state->executedShapeCount;
}

static void execute_queued_shape(
    uint16_t queueSelector,
    uint16_t compiledShapeToken,
    uint16_t screenAddress,
    uint16_t executorTableOffset,
    void *user)
{
    DrawBridge *bridge = (DrawBridge *)user;
    (void)queueSelector;
    (void)executorTableOffset;
    execute_one(bridge, compiledShapeToken, screenAddress);
}

RastanFrameShapesStatus Rastan_FrameShapesDraw(
    RastanFrameShapesState *state,
    uint16_t rawScreenOffset2A31)
{
    DrawBridge bridge;
    RastanDrawAttractTailResult tail;

    if (!Rastan_FrameShapesStateIsReady(state))
        return RASTAN_FRAME_SHAPES_BAD_ARGUMENT;

    state->lastExecStatus = RAST_SHAPE_EXEC_OK;
    state->executedShapeCount = 0u;
    bridge.state = state;
    bridge.status = RASTAN_FRAME_SHAPES_OK;

    /* Capture is a host presentation seam: it observes the pending list
     * before the destructive draw drain, leaving the retail draw order
     * and subsequent attract-mode tail intact. */
    if (state->captureQueues != NULL)
        state->captureQueues(state->queues, rawScreenOffset2A31, state->captureUser);
    Rastan_DrawDrain(state->queues, execute_queued_shape, &bridge);
    if (bridge.status != RASTAN_FRAME_SHAPES_OK)
        return bridge.status;

    tail = Rastan_DrawAttractTail(
        state->controlVectorTarget,
        state->frameCounter,
        rawScreenOffset2A31,
        state->tables->groupBase);
    if (tail.draw)
        execute_one(&bridge, tail.compiledShapeToken, tail.screenAddress);
    return bridge.status;
}

RastanFrameShapesStatus Rastan_FrameShapesRestore(
    RastanFrameShapesState *state,
    uint16_t rawScreenOffset2A31)
{
    RastanShapeRestoreResult result;

    if (!Rastan_FrameShapesStateIsReady(state))
        return RASTAN_FRAME_SHAPES_BAD_ARGUMENT;

    state->restoredRecordCount = 0u;
    state->restoredGeneratedRecordCount = 0u;
    state->restoredRopeRecordCount = 0u;

    /* Rope drawing and generated sprite drawing share the native undo
     * chain. Drain them in their recorded order when the resident bank
     * is available, rather than restoring each kind in a separate pass. */
    if (state->mixedRestoreBank03 != NULL)
    {
        RastanRestoreMixedResult mixed;
        RastanSwingingRopeRenderStatus mixedStatus =
            Rastan_RestorePortableMixed(
                state->mixedRestoreBank03,
                state->mixedRestoreBank03Size,
                state->code,
                rawScreenOffset2A31,
                state->restoreCallerCpuSp,
                state->restoreState,
                state->memory,
                &mixed);
        if (mixedStatus != RAST_ROPE_RENDER_OK)
            return RASTAN_FRAME_SHAPES_RESTORE_FAILED;
        state->restoredRecordCount = mixed.restoreRecordCount;
        state->restoredGeneratedRecordCount = mixed.generatedRecordCount;
        state->restoredRopeRecordCount = mixed.ropeRecordCount;
        state->lastExecStatus = RAST_SHAPE_EXEC_OK;
        return RASTAN_FRAME_SHAPES_OK;
    }

    state->lastExecStatus = Rastan_ShapeRestoreGenerated(
        state->code,
        rawScreenOffset2A31,
        state->restoreCallerCpuSp,
        state->restoreState,
        state->memory,
        &result);
    if (state->lastExecStatus != RAST_SHAPE_EXEC_OK)
        return RASTAN_FRAME_SHAPES_RESTORE_FAILED;

    state->restoredRecordCount = result.restoreRecordCount;
    state->restoredGeneratedRecordCount = result.restoreRecordCount;
    return RASTAN_FRAME_SHAPES_OK;
}

