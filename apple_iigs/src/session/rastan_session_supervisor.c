/*
 CeimGS - Session supervision

 Coordinate native frame execution and session state routing.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_session_dispatch_internal.h"

static uint16_t abs_sub16(uint16_t a, uint16_t b)
{
    uint16_t d = (uint16_t)(a - b);
    if ((d & 0x8000u) != 0u)
    {
        d = (uint16_t)(~d + 1u);
    }
    return d;
}

static void build_sfx_disable_plan(
    uint16_t accessControlWord,
    RastanSessionSfxDisablePlan *out)
{
    unsigned pass;
    uint16_t reg;
    size_t n = 0u;
    if (out == 0)
        return;
    out->accessControlWord = accessControlWord;
    for (pass = 0u; pass < RASTAN_SESSION_SFX_DOC_STOP_PASSES; ++pass)
    {
        for (reg = RASTAN_SESSION_SFX_DOC_FIRST_REG;
             reg <= RASTAN_SESSION_SFX_DOC_LAST_REG;
             ++reg) {
            out->docWrites[n].reg = (uint8_t)reg;
            out->docWrites[n].value = RASTAN_SESSION_SFX_DOC_STOP_VALUE;
            ++n;
        }
    }
    out->docWriteCount = n;
}

static void execute_sfx_disable(
    RastanSessionState *state,
    const RastanSessionHooks *hooks)
{
    const RastanSessionAudioControlBinding *b;
    unsigned i;
    if (hooks == 0 || hooks->audioControlBinding == 0)
        return;
    b = hooks->audioControlBinding;
    build_sfx_disable_plan(state->stereoCardWord, b->sfxDisablePlanOut);
    if (b->sharedSfxState != 0)
    {
        for (i = 0u; i < RASTAN_SESSION_SFX_SLOT_COUNT; ++i)
            b->sharedSfxState->slotWord0[i] = 0xFFFFu;
    }
}

static void execute_music_disable(const RastanSessionHooks *hooks)
{
    const RastanSessionAudioControlBinding *b;
    RastanSessionMusicReleasePlan *out;
    int i;
    if (hooks == 0 || hooks->audioControlBinding == 0)
        return;
    b = hooks->audioControlBinding;
    out = b->musicReleasePlanOut;
    if (out != 0)
        out->publicationCount = 0u;
    if (b->channelWord0 == 0 || b->channelWord1 == 0)
        return;
    for (i = RASTAN_SESSION_MUSIC_CHANNEL_COUNT - 1; i >= 0; --i)
    {
        if (b->channelWord1[i] == 0u)
        {
            b->channelWord0[i] >>= 1;
            b->channelWord1[i] = 0xFF80u;
            if (out != 0)
            {
                size_t n = out->publicationCount++;
                out->channel[n] = (uint8_t)i;
                out->channelWord0[n] = b->channelWord0[i];
                out->channelWord1[n] = b->channelWord1[i];
            }
        }
    }
}

uint16_t Rastan_SessionPrepare(
    RastanSessionState *state,
    const RastanSessionHooks *hooks)
{
    if (state->phaseAuxState != 0u)
    {
        const RastanSessionPhaseRebuildBinding *b;
        RastanPhaseRebuildExecution localExecution;
        RastanPhaseRebuildExecution *execution;
        RastanPhaseRebuildExecStatus status;

        /* Pass184: $0185 -> $1F1C(A=0) has one typed orchestration owner.
         * phaseRebuild/raw1F1C remain ABI/history only and are never selected. */
        if (hooks == 0 || hooks->phaseRebuildBinding == 0 ||
            hooks->phaseRebuildBinding->state == 0 ||
            hooks->phaseRebuildBinding->services == 0)
            return RASTAN_SESSION_PREP_PC;

        b = hooks->phaseRebuildBinding;
        execution = b->executionOut != 0 ? b->executionOut : &localExecution;
        b->state->phaseAuxState = (int16_t)state->phaseAuxState;
        b->state->reserveLives = state->reserveLives;
        b->state->credits = state->credits;
        b->state->dp44 = state->dp44;

        status = Rastan_ExecutePhaseRebuild(
            b->state, 0, b->services, b->maxAttempts, execution);
        if (b->statusOut != 0)
            *b->statusOut = status;

        state->phaseAuxState = (uint16_t)b->state->phaseAuxState;
        state->reserveLives = b->state->reserveLives;
        state->credits = b->state->credits;
        state->dp44 = b->state->dp44;

        if (status != RAST_PHASE_EXEC_OK)
            return RASTAN_SESSION_PREP_PC;
        if (execution->result == RAST_PHASE_REBUILD_TAIL_TO_SESSION_TRANSITION)
            return RASTAN_SESSION_HIGHLEVEL_PC;

        state->keyboardPaddleCache0 = 0x0030u;
        state->keyboardPaddleCache1 = 0x0030u;
    }
    return RASTAN_SESSION_POLL_PC;
}

void Rastan_SessionBeginPoll(RastanSessionState *state)
{
    state->dp44 = (uint16_t)(state->dp44 + 1u);
}

RastanSessionKeyAction Rastan_SessionHandleKey(
    RastanSessionState *state,
    uint8_t key,
    bool modifierBit1,
    const RastanSessionHooks *hooks)
{
    /* $01A7..$01B6: keyboard backend reserves high-bit '1'..'9'. */
    if (state->inputDeviceOffset != RASTAN_INPUT_JOYSTICK &&
        key >= 0xB1u && key < 0xBAu) {
        return RASTAN_SESSION_KEY_CONTINUE_FRAME;
    }

    /* $01FB..$0205: without C025 bit 1, only $2AA1 is cleared. */
    if (!modifierBit1)
    {
        state->pauseDocSnapshotWord0 = 0u;
        return RASTAN_SESSION_KEY_CONTINUE_FRAME;
    }

    if (key == 0x9Bu && state->dp44 >= 2u)
    {
        /* Pass183: released $01C9..$01FA PAUSED path is executed through
         * the typed Pass83 owner.  debugCapture is ABI/history only. */
        if (hooks != 0 && hooks->pauseBinding != 0)
        {
            const RastanSessionPauseBinding *b = hooks->pauseBinding;
            RastanPauseStatus st = Rastan_PauseExecute(
                b->state, b->io, b->resultOut);
            if (b->statusOut != 0)
                *b->statusOut = st;
            if (st == RASTAN_PAUSE_OK && b->state != 0)
            {
                state->pauseDocSnapshotWord0 =
                    (uint16_t)((uint16_t)b->state->savedDocControl[0] |
                               ((uint16_t)b->state->savedDocControl[1] << 8));
            }
        }
        return RASTAN_SESSION_KEY_PAUSED;
    }

    /* $0208: SFX flag. Zero is disabled (Passes 51/114). */
    if (key == 0x93u)
    {
        state->sfxFlag ^= 0xFFFFu;
        if ((state->sfxFlag & 0x8000u) == 0u)
        {
            /* Pass182: exact $0208..$024B inline owner, no host fallback. */
            execute_sfx_disable(state, hooks);
        }
        return RASTAN_SESSION_KEY_SFX_TOGGLED;
    }

    /* $024C: MUSIC flag. Zero schedules the seven-channel release path. */
    if (key == 0x8Du)
    {
        state->musicFlag ^= 0xFFFFu;
        if ((state->musicFlag & 0x8000u) == 0u)
        {
            /* Pass182: exact $024C..$027D seven-channel publication owner. */
            execute_music_disable(hooks);
        }
        return RASTAN_SESSION_KEY_MUSIC_TOGGLED;
    }

    /* $027E: same stereo-card relation XOR proved independently by Pass 114. */
    if (key == 0x83u)
    {
        /* Pass182: released $027E..$0290 is the state XOR itself; the
         * historical publication/raw callbacks are ABI-only and never selected. */
        state->stereoCardWord ^= state->soundVolume;
        return RASTAN_SESSION_KEY_STEREO_TOGGLED;
    }

    if (key == 0x8Bu)
    {
        state->inputDeviceOffset = RASTAN_INPUT_KEYBOARD;
        return RASTAN_SESSION_KEY_SELECT_KEYBOARD;
    }

    if (key == 0x8Au)
    {
        state->inputDeviceOffset = RASTAN_INPUT_JOYSTICK;
        return RASTAN_SESSION_KEY_SELECT_JOYSTICK;
    }

    if (key == 0x92u)
    {
        state->reserveLives = 0u;
        state->credits = 0u;
        state->savedReserveLives0 = 0u;
        state->savedReserveLives1 = 0u;
        state->savedCredits0 = 0u;
        state->savedCredits1 = 0u;
        state->playerMode = 0u;
        state->sessionTransitionRequest = (uint16_t)(state->sessionTransitionRequest + 1u);
        return RASTAN_SESSION_KEY_FORCE_HIGHLEVEL;
    }

    state->pauseDocSnapshotWord0 = 0u;
    return RASTAN_SESSION_KEY_CONTINUE_FRAME;
}

void Rastan_SessionPreFrame(
    RastanSessionState *state,
    const RastanSessionHooks *hooks)
{
    /* Anti-stall timer counts simulation updates. Every 16 updates compare
     * absolute displacement from the saved X, so travelling backwards can
     * reset the timer too. Kills and pickups are not direct reset tests. */
    uint16_t x = (uint16_t)(state->dpB4 + 1u);

    if ((x & 0x000Fu) == 0u)
    {
        if (abs_sub16(state->world2E81, state->dpBC) >= state->dpB6)
        {
            state->dpBC = state->world2E81;
            x = 0u;
        }
        else if (x >= state->dpB8)
        {
            /*
             * Pass179: the released $02:02FF JSR $C26F edge now enters the
             * typed Pass110 pest-wave owner directly.  The historical
             * pestWave/rawC26F callbacks remain ABI/history only and are never
             * selected by the commercial supervisor.
             */
            if (hooks != 0 && hooks->pestWaveBinding != 0)
            {
                const RastanSessionPestWaveBinding *binding =
                    hooks->pestWaveBinding;
                RastanPestWaveResult pestResult = Rastan_PestWaveTrigger(
                    binding->viewX, binding->viewY, binding->scratch);
                if (binding->resultOut != 0)
                    *binding->resultOut = pestResult;
            }
            /* Escalation shortens both the wait and required displacement.
             * The >=255 guard eventually stops further halving. */
            if (state->dpB8 >= 0x00FFu)
            {
                state->dpBA = (uint16_t)(state->dpBA + 1u);
                state->dpB8 >>= 1;
                state->dpB6 >>= 1;
            }
            state->dpBC = state->world2E81;
            x = 0u;
        }
    }
    state->dpB4 = x;

    state->timer45E9 = (uint16_t)(state->timer45E9 - 1u);
    if (state->timer45E9 == 0u && hooks != 0 && hooks->itemHudIo != 0)
    {
        /* Pass180: released $031E JSR $44BB -> typed Pass64 clear owner. */
        (void)Rastan_HudNecklaceClear(hooks->itemHudIo);
    }

    state->timer45EB = (uint16_t)(state->timer45EB - 1u);
    if (state->timer45EB == 0u && hooks != 0 && hooks->itemHudIo != 0)
    {
        /* Pass180: released $0326 JSR $44DE -> typed Pass64 clear owner. */
        (void)Rastan_HudRodClear(hooks->itemHudIo);
    }

    /* Two-phase publication keeps the current broadcast stable while
     * objects are being dispatched. A new qualifying death writes pending
     * instead of changing the type tested by later objects in this frame. */
    state->rodBroadcastEnemyType = state->rodPendingEnemyType;
    state->rodPendingEnemyType = 0u;
}

uint16_t Rastan_SessionRunFrameAndRouteInternal(
    RastanSessionState *state,
    const RastanSessionHooks *hooks,
    RastanSessionFrameReport *frameReportOut,
    RastanSessionPipelineInvoke invoke,
    void *invokeContext)
{
    /* MP16: host-only diagnostic output. Reinitialize on every call, including
     * the no-pipeline case, so a prior frame cannot leave a stale failure. */
    if (frameReportOut != 0)
    {
        frameReportOut->pipelineInvoked = false;
        frameReportOut->pipelineResult = RASTAN_PLAYER_PIPELINE_OK;
        frameReportOut->encounterInvoked = false;
        frameReportOut->encounterResult = RAST_ENCOUNTER_IDLE;
    }
    if (hooks != 0 &&
        hooks->playerFrameState != 0 &&
        hooks->playerFrameServices != 0) {
        RastanPlayerMoveState *playerMoveState =
            hooks->playerFrameServices->playerMoveState;
        const RastanPlayerMoveServices *playerMoveServices =
            hooks->playerFrameServices->playerMoveServices;

        /*
         * Pass249: DP $44 and DP $48 are shared resident direct-page words, not
         * separate session/player copies.  The portable model keeps both struct
         * views for ABI compatibility, so synchronize them at the exact Pass61
         * -> Pass155 frame boundary.  Publish $48 back even if a later typed
         * stage reports an error: the retail producer precedes the $0361 observer.
         */
        if (playerMoveState != 0 && playerMoveServices != 0)
        {
            playerMoveState->raw44 = state->frameCounter;
            playerMoveState->raw48 = state->sessionTransitionRequest;
        }

        /*
         * Pass175: the complete retail $0332..$035D owner is now typed through
         * Pass170..174.  The historical whole-frame host callback remains only
         * in the public hook struct for source/ABI history and is never selected
         * by the commercial supervisor, including pre-execution failures.
         */
        {
            RastanPlayerPipelineResult pipelineResult =
                invoke != 0
                    ? invoke(hooks->playerFrameState,
                             hooks->playerFrameServices, invokeContext)
                    : Rastan_PlayerPipelineRun(
                        hooks->playerFrameState, hooks->playerFrameServices);
            if (frameReportOut != 0)
            {
                frameReportOut->pipelineInvoked = true;
                frameReportOut->pipelineResult = pipelineResult;
            }
        }

        if (playerMoveState != 0 && playerMoveServices != 0)
            state->sessionTransitionRequest = playerMoveState->raw48;
    }

    if (state->sessionTransitionRequest != 0u)
    {
        return RASTAN_SESSION_HIGHLEVEL_PC;
    }

    if (hooks != 0)
    {
        /*
         * Pass176: the normal retail $0365 JSR $3DE7 owner is now the typed
         * Pass111 encounter scheduler.  The historical semantic/raw callbacks
         * remain in the public hook struct for ABI history but are never
         * selected by the commercial supervisor.  DP $68 remains raw.
         */
        if (hooks->encounterState != 0 &&
            hooks->encounterFrame != 0 &&
            hooks->encounterContext != 0) {
            RastanEncounterStepResult encounterResult =
                Rastan_EncounterSchedulerStep(
                    hooks->encounterState,
                    hooks->encounterFrame,
                    hooks->encounterContext,
                    hooks->encounterSpawnOut);
            if (frameReportOut != 0)
            {
                frameReportOut->encounterInvoked = true;
                frameReportOut->encounterResult = encounterResult;
            }
        }
        /*
         * Pass177: the following retail $0368 JSR $359D owner is the typed
         * Pass112 health/status executor.  Historical semantic/raw callbacks
         * remain in the hook struct for ABI history but are never selected.
         */
        if (hooks->healthStatusState != 0)
        {
            RastanHealthStatusOutput localHealthOutput;
            RastanHealthStatusOutput *healthOutput = hooks->healthStatusOutput;
            if (healthOutput == 0)
                healthOutput = &localHealthOutput;
            Rastan_HealthStatusStep(
                hooks->healthStatusState,
                state->frameCounter,
                healthOutput);
            /* Pass178: $35E4 direct JSL $03:01B1 is no longer a host/raw
             * boundary.  Submit the exact Pass112 request through the restored
             * Pass149 typed facade.  UINT16_MAX denotes a resident/non-DCB
             * caller; the Pass51 backend does not consume DCB identity. */
            if (healthOutput->waveRequest.emitted)
            {
                (void)Rastan_AudioSubmitWave(
                    hooks->audioServices, UINT16_MAX,
                    healthOutput->waveRequest.a,
                    healthOutput->waveRequest.x,
                    healthOutput->waveRequest.y);
            }
        }
    }
    return RASTAN_SESSION_PREP_PC;
}

/* Original routing entry; the production presented entry shares the same
 * scheduler and preserves the $0361..$0370 retail routing ABI. */
uint16_t Rastan_SessionRunFrameAndRoute(
    RastanSessionState *state,
    const RastanSessionHooks *hooks)
{
    return Rastan_SessionRunFrameAndRouteInternal(state, hooks, 0, NULL, NULL);
}
