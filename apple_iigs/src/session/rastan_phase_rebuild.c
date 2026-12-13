/*
 CeimGS - Phase reconstruction

 Prepare native game state and resources when rebuilding a phase.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_phase_rebuild.h"

#include <string.h>

static const uint16_t kFirstCheckpoint[12] = {
    0u, 4u, 9u, 10u, 15u, 17u, 18u, 24u, 27u, 28u, 32u, 34u
};

static int emit(
    RastanPhaseRebuildPlan *p,
    RastanPhaseRebuildEventKind kind,
    uint16_t a,
    uint16_t x,
    uint16_t y)
{
    RastanPhaseRebuildEvent *e;
    if (p->eventCount >= RAST_PHASE_REBUILD_MAX_EVENTS)
        return 0;
    e = &p->events[p->eventCount++];
    e->kind = kind;
    e->a = a;
    e->x = x;
    e->y = y;
    return 1;
}

int Rastan_BuildPhaseRebuildPlan(
    uint16_t phaseIndex,
    int16_t phaseAuxState,
    int16_t modeArg,
    uint16_t activePlayer,
    uint16_t loadedWidthBytes,
    uint16_t loadedHeightCells,
    RastanPhaseRebuildPlan *out)
{
    if (out == 0)
        return 0;

    /* Retail normal phases are 0..11. Phase 12 is reachable only through the
     * signed-negative transition-presenter path and tail-routes to $1905. */
    if (phaseIndex > 12u || (phaseIndex == 12u && phaseAuxState >= 0))
        return 0;

    memset(out, 0, sizeof(*out));
    out->phaseIndex = phaseIndex;
    out->entryPhaseAuxState = phaseAuxState;
    out->exitPhaseAuxState = phaseAuxState;
    out->modeArg = modeArg;
    out->activePlayer = activePlayer;
    out->loadedWidthBytes = loadedWidthBytes;
    out->loadedHeightCells = loadedHeightCells;
    out->firstCheckpointIndex = 0xFFFFu;

    if (!emit(out, RAST_PHASE_EVT_AUDIO_QUIESCE_270C, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_STATUS_REFRESH_0AC0, 0u, 0u, 0u))
        return 0;

    if (phaseAuxState < 0)
    {
        if (!emit(out, RAST_PHASE_EVT_TRANSITION_PRESENT_230B, 0u, 0u, 0u))
            return 0;
        if (phaseIndex == 12u)
        {
            out->result = RAST_PHASE_REBUILD_TAIL_TO_SESSION_TRANSITION;
            if (!emit(out, RAST_PHASE_EVT_TERMINAL_ZERO_RESERVE_CREDITS, 0u, 0u, 0u) ||
                !emit(out, RAST_PHASE_EVT_SCOREBOARD_INIT_1527, 0u, 0u, 0u) ||
                !emit(out, RAST_PHASE_EVT_TERMINAL_COPY_STATUS_06A9_9E00,
                      0x003Fu, 0x06A9u, 0x9E00u) ||
                !emit(out, RAST_PHASE_EVT_TAIL_SESSION_TRANSITION_1905, 0u, 0u, 0u))
                return 0;
            return 1;
        }
    }

    if (!emit(out, RAST_PHASE_EVT_CLEAR_DP44, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_MASK_SHADOW_AND_VIDEO, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_CLEAR_STAGE_SHADOW_298D, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_BUILD_PLAYER_ROUND_TEXT, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_RESOURCE_PREP_2474_RETRY, 0u, 0x0004u, 0u) ||
        !emit(out, RAST_PHASE_EVT_MEMORY_LZW_DECODE_2B29, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_DISK_PROTECTION_ACQUIRE_58A3_RETRY, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_DISK_PROTECTION_VERDICT_5995, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_COMPILE_RESIDENT_SHAPES_3297, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_LOAD_STAGE_22CB_RETRY,
              0u, loadedWidthBytes, loadedHeightCells) ||
        !emit(out, RAST_PHASE_EVT_CLEAR_PHASE_AUX, 0u, 0u, 0u))
        return 0;

    out->exitPhaseAuxState = 0;

    if (modeArg < 0)
    {
        out->result = RAST_PHASE_REBUILD_RETURN_RESOURCE_ONLY;
        return emit(out, RAST_PHASE_EVT_RESOURCE_ONLY_RETURN, 0u, 0u, 0u);
    }

    out->result = RAST_PHASE_REBUILD_RETURN_FULL;
    out->firstCheckpointIndex = kFirstCheckpoint[phaseIndex];

    if (!emit(out, RAST_PHASE_EVT_DCB_PLAYER_BOOTSTRAP_8B5E, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_INSTALL_FIRST_CHECKPOINT,
              out->firstCheckpointIndex, activePlayer, 0u) ||
        !emit(out, RAST_PHASE_EVT_GAMEPLAY_HUD_RESET_099D, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_FIXED_ACTIVATION_INIT_26E6, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_SECTION_SPECIAL_INIT_41FD, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_CLEAR_CHECKPOINT_PALETTE_296C, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_BUILD_INITIAL_VIEWPORT_03C7, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_REDRAW_ACTIVE_ITEM_HUD, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_INSTALL_CHECKPOINT_PALETTE, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_PHASE_AUDIO_INIT_030000, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_PUBLISH_PHASE_AUDIO_TAIL, 0u, 0u, 0u) ||
        !emit(out, RAST_PHASE_EVT_RETURN, 0u, 0u, 0u))
        return 0;

    return 1;
}

static RastanPhaseRebuildExecStatus exec_fail(
    RastanPhaseRebuildExecution *out,
    RastanPhaseRebuildExecStatus status,
    RastanPhaseRebuildEventKind event)
{
    out->status = status;
    out->failedEvent = event;
    return status;
}

static int simple_ok(int (*fn)(void *), void *user)
{
    return fn(user) != 0;
}

static int preflight_phase_services(
    uint16_t phaseIndex,
    int16_t phaseAuxState,
    int16_t modeArg,
    const RastanPhaseRebuildServices *s)
{
    if (s == 0 || s->audioQuiesce270C == 0 || s->statusRefresh0AC0 == 0)
        return 0;

    if (phaseAuxState < 0)
    {
        if (s->transitionPresent230B == 0)
            return 0;
        if (phaseIndex == 12u)
        {
            return s->scoreboardInit1527 != 0 &&
                   s->terminalCopyStatus != 0 &&
                   s->tailSessionTransition1905 != 0;
        }
    }

    if (s->maskShadowAndVideo == 0 ||
        s->clearStageShadow298D == 0 ||
        s->buildPlayerRoundText == 0 ||
        s->resourcePrep2474 == 0 ||
        s->memoryLzwDecode2B29 == 0 ||
        s->protectionAcquire58A3 == 0 ||
        s->protectionVerdict5995 == 0 ||
        s->compileResidentShapes3297 == 0 ||
        s->loadStage22CB == 0 ||
        s->diskBPrompt2C07 == 0)
        return 0;

    if (modeArg < 0)
        return 1;

    return s->dcbPlayerBootstrap8B5E != 0 &&
           s->installFirstCheckpoint != 0 &&
           s->gameplayHudReset099D != 0 &&
           s->fixedActivationInit26E6 != 0 &&
           s->sectionSpecialInit41FD != 0 &&
           s->clearCheckpointPalette296C != 0 &&
           s->buildInitialViewport03C7 != 0 &&
           s->redrawActiveItemHud != 0 &&
           s->installCheckpointPalette != 0 &&
           s->phaseAudioInit030000 != 0 &&
           s->publishPhaseAudioTail != 0;
}

RastanPhaseRebuildExecStatus Rastan_ExecutePhaseRebuild(
    RastanPhaseRebuildRuntimeState *state,
    int16_t modeArg,
    const RastanPhaseRebuildServices *services,
    unsigned maxAttempts,
    RastanPhaseRebuildExecution *out)
{
    RastanPhaseRebuildExecution localOut;
    RastanPhaseRebuildExecution *exec = out != 0 ? out : &localOut;
    const int16_t entryAux = state != 0 ? state->phaseAuxState : 0;
    uint16_t error = 0u;
    RastanPhaseServiceResult sr;

    memset(exec, 0, sizeof(*exec));
    exec->status = RAST_PHASE_EXEC_INVALID_ARGUMENT;
    exec->failedEvent = RAST_PHASE_EVT_RETURN;

    if (state == 0 || state->phaseIndex > 12u ||
        (state->phaseIndex == 12u && state->phaseAuxState >= 0))
        return exec->status;

    if (!preflight_phase_services(state->phaseIndex, state->phaseAuxState,
                                  modeArg, services))
        return exec_fail(exec, RAST_PHASE_EXEC_MISSING_SERVICE,
                         RAST_PHASE_EVT_AUDIO_QUIESCE_270C);

    if (!simple_ok(services->audioQuiesce270C, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_AUDIO_QUIESCE_270C);
    if (!simple_ok(services->statusRefresh0AC0, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_STATUS_REFRESH_0AC0);

    if (state->phaseAuxState < 0)
    {
        if (!simple_ok(services->transitionPresent230B, services->user))
            return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                             RAST_PHASE_EVT_TRANSITION_PRESENT_230B);

        if (state->phaseIndex == 12u)
        {
            state->reserveLives = 0u;
            state->credits = 0u;
            if (!simple_ok(services->scoreboardInit1527, services->user))
                return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                                 RAST_PHASE_EVT_SCOREBOARD_INIT_1527);
            if (!services->terminalCopyStatus(0x003Fu, 0x06A9u, 0x9E00u,
                                              services->user))
                return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                                 RAST_PHASE_EVT_TERMINAL_COPY_STATUS_06A9_9E00);
            if (!simple_ok(services->tailSessionTransition1905, services->user))
                return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                                 RAST_PHASE_EVT_TAIL_SESSION_TRANSITION_1905);
            if (!Rastan_BuildPhaseRebuildPlan(
                    state->phaseIndex, entryAux, modeArg, state->activePlayer,
                    state->loadedWidthBytes, state->loadedHeightCells,
                    &exec->plan))
                return exec_fail(exec, RAST_PHASE_EXEC_INVALID_ARGUMENT,
                                 RAST_PHASE_EVT_TAIL_SESSION_TRANSITION_1905);
            exec->result = RAST_PHASE_REBUILD_TAIL_TO_SESSION_TRANSITION;
            exec->status = RAST_PHASE_EXEC_OK;
            return exec->status;
        }
    }

    state->dp44 = 0u;
    if (!simple_ok(services->maskShadowAndVideo, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_MASK_SHADOW_AND_VIDEO);
    if (!simple_ok(services->clearStageShadow298D, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_CLEAR_STAGE_SHADOW_298D);
    if (!services->buildPlayerRoundText(state->phaseIndex, state->activePlayer,
                                        services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_BUILD_PLAYER_ROUND_TEXT);

    for (;;)
    {
        ++exec->resourceAttempts;
        error = 0u;
        sr = services->resourcePrep2474(state->phaseIndex, 0x0004u, 0u,
                                        &error, services->user);
        if (sr == RAST_PHASE_SERVICE_OK)
            break;
        if (sr == RAST_PHASE_SERVICE_FAILED)
            return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                             RAST_PHASE_EVT_RESOURCE_PREP_2474_RETRY);
        if (!services->diskBPrompt2C07(error, services->user))
            return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                             RAST_PHASE_EVT_RESOURCE_PREP_2474_RETRY);
        if (maxAttempts != 0u && exec->resourceAttempts >= maxAttempts)
            return exec_fail(exec, RAST_PHASE_EXEC_RETRY_LIMIT,
                             RAST_PHASE_EVT_RESOURCE_PREP_2474_RETRY);
    }

    if (!simple_ok(services->memoryLzwDecode2B29, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_MEMORY_LZW_DECODE_2B29);

    for (;;)
    {
        ++exec->protectionAttempts;
        sr = services->protectionAcquire58A3(services->user);
        if (sr == RAST_PHASE_SERVICE_OK)
            break;
        if (sr == RAST_PHASE_SERVICE_FAILED)
            return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                             RAST_PHASE_EVT_DISK_PROTECTION_ACQUIRE_58A3_RETRY);
        if (!services->diskBPrompt2C07(0x0045u, services->user))
            return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                             RAST_PHASE_EVT_DISK_PROTECTION_ACQUIRE_58A3_RETRY);
        if (maxAttempts != 0u && exec->protectionAttempts >= maxAttempts)
            return exec_fail(exec, RAST_PHASE_EXEC_RETRY_LIMIT,
                             RAST_PHASE_EVT_DISK_PROTECTION_ACQUIRE_58A3_RETRY);
    }

    if (!simple_ok(services->protectionVerdict5995, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_DISK_PROTECTION_VERDICT_5995);
    if (!simple_ok(services->compileResidentShapes3297, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_COMPILE_RESIDENT_SHAPES_3297);

    for (;;)
    {
        uint16_t width = 0u;
        uint16_t height = 0u;
        ++exec->stageAttempts;
        error = 0u;
        sr = services->loadStage22CB(state->phaseIndex, &width, &height,
                                     &error, services->user);
        if (sr == RAST_PHASE_SERVICE_OK)
        {
            state->loadedWidthBytes = width;
            state->loadedHeightCells = height;
            break;
        }
        if (sr == RAST_PHASE_SERVICE_FAILED)
            return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                             RAST_PHASE_EVT_LOAD_STAGE_22CB_RETRY);
        if (!services->diskBPrompt2C07(error, services->user))
            return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                             RAST_PHASE_EVT_LOAD_STAGE_22CB_RETRY);
        if (maxAttempts != 0u && exec->stageAttempts >= maxAttempts)
            return exec_fail(exec, RAST_PHASE_EXEC_RETRY_LIMIT,
                             RAST_PHASE_EVT_LOAD_STAGE_22CB_RETRY);
    }

    state->phaseAuxState = 0;

    if (modeArg < 0)
    {
        state->firstCheckpointIndex = 0xFFFFu;
        if (!Rastan_BuildPhaseRebuildPlan(
                state->phaseIndex, entryAux, modeArg, state->activePlayer,
                state->loadedWidthBytes, state->loadedHeightCells,
                &exec->plan))
            return exec_fail(exec, RAST_PHASE_EXEC_INVALID_ARGUMENT,
                             RAST_PHASE_EVT_RESOURCE_ONLY_RETURN);
        exec->result = RAST_PHASE_REBUILD_RETURN_RESOURCE_ONLY;
        exec->status = RAST_PHASE_EXEC_OK;
        return exec->status;
    }

    if (!simple_ok(services->dcbPlayerBootstrap8B5E, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_DCB_PLAYER_BOOTSTRAP_8B5E);

    if (!Rastan_BuildPhaseRebuildPlan(
            state->phaseIndex, entryAux, modeArg, state->activePlayer,
            state->loadedWidthBytes, state->loadedHeightCells,
            &exec->plan))
        return exec_fail(exec, RAST_PHASE_EXEC_INVALID_ARGUMENT,
                         RAST_PHASE_EVT_INSTALL_FIRST_CHECKPOINT);
    state->firstCheckpointIndex = exec->plan.firstCheckpointIndex;

    if (!services->installFirstCheckpoint(state->firstCheckpointIndex,
                                          state->activePlayer, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_INSTALL_FIRST_CHECKPOINT);
    if (!simple_ok(services->gameplayHudReset099D, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_GAMEPLAY_HUD_RESET_099D);
    if (!simple_ok(services->fixedActivationInit26E6, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_FIXED_ACTIVATION_INIT_26E6);
    if (!simple_ok(services->sectionSpecialInit41FD, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_SECTION_SPECIAL_INIT_41FD);
    if (!simple_ok(services->clearCheckpointPalette296C, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_CLEAR_CHECKPOINT_PALETTE_296C);
    if (!simple_ok(services->buildInitialViewport03C7, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_BUILD_INITIAL_VIEWPORT_03C7);
    if (!simple_ok(services->redrawActiveItemHud, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_REDRAW_ACTIVE_ITEM_HUD);
    if (!services->installCheckpointPalette(state->firstCheckpointIndex,
                                            services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_INSTALL_CHECKPOINT_PALETTE);
    if (!services->phaseAudioInit030000(state->phaseIndex, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_PHASE_AUDIO_INIT_030000);
    if (!services->publishPhaseAudioTail(state->phaseIndex, services->user))
        return exec_fail(exec, RAST_PHASE_EXEC_SERVICE_FAILED,
                         RAST_PHASE_EVT_PUBLISH_PHASE_AUDIO_TAIL);

    exec->result = RAST_PHASE_REBUILD_RETURN_FULL;
    exec->status = RAST_PHASE_EXEC_OK;
    return exec->status;
}
