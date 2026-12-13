/*
 CeimGS - Respawn initialization

 Reconstruct native player and stage preparation for respawn.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_respawn_bootstrap.h"

#include <string.h>

static const uint16_t kPhaseSeed[RASTAN_RESPAWN_PHASE_COUNT] = {
    0x0280u, 0x0280u, 0xFFFFu,
    0x0280u, 0x0280u, 0xFFFFu,
    0x0280u, 0x0280u, 0xFFFFu,
    0x0280u, 0x0280u, 0xFFFFu
};

static const uint16_t kPhaseAudioA[3] = { 0x0F1Bu, 0x1D88u, 0x2E85u };
static const uint16_t kPhaseAudioTailLo[3] = { 0x11E1u, 0x1D88u, 0x3004u };

static const uint8_t kRoundPair[RASTAN_RESPAWN_PHASE_COUNT][2] = {
    { 0xB1u,0xC1u }, { 0xB1u,0xC2u }, { 0xB1u,0xC3u },
    { 0xB2u,0xC1u }, { 0xB2u,0xC2u }, { 0xB2u,0xC3u },
    { 0xB3u,0xC1u }, { 0xB3u,0xC2u }, { 0xB3u,0xC3u },
    { 0xB4u,0xC1u }, { 0xB4u,0xC2u }, { 0xB4u,0xC3u }
};

static const uint8_t kReadyTemplate[16] = {
    0x0Fu,0xD0u,0xCCu,0xC1u,0xD9u,0xC5u,0xD2u,0xA0u,
    0xB1u,0xA0u,0xD2u,0xC5u,0xC1u,0xC4u,0xD9u,0xA1u
};

static const uint8_t kRoundTemplate[18] = {
    0x11u,0xC5u,0xCEu,0xD4u,0xC5u,0xD2u,0xC9u,0xCEu,0xC7u,
    0xA0u,0xD2u,0xCFu,0xD5u,0xCEu,0xC4u,0xA0u,0xB1u,0xC1u
};

static RastanRespawnStatus fail(
    RastanRespawnExecution *execution,
    RastanRespawnStatus status,
    RastanRespawnService service)
{
    if (execution != NULL)
    {
        execution->status = status;
        execution->failedService = service;
    }
    return status;
}

static int call_void(
    RastanRespawnVoidService service,
    void *user,
    RastanRespawnService id,
    RastanRespawnExecution *execution)
{
    if (service == NULL)
    {
        (void)fail(execution, RASTAN_RESPAWN_SERVICE_MISSING, id);
        return 0;
    }
    if (!service(user))
    {
        (void)fail(execution, RASTAN_RESPAWN_SERVICE_FAILED, id);
        return 0;
    }
    return 1;
}

bool Rastan_BuildRespawnPresentation(
    uint16_t phaseIndex,
    uint16_t activePlayer,
    RastanRespawnPresentation *out)
{
    if (out == NULL || phaseIndex >= RASTAN_RESPAWN_PHASE_COUNT || activePlayer > 1u)
        return false;

    memcpy(out->playerReady, kReadyTemplate, sizeof(kReadyTemplate));
    memcpy(out->enteringRound, kRoundTemplate, sizeof(kRoundTemplate));

    out->playerReady[8] = (uint8_t)(0xB0u | (uint8_t)(activePlayer + 1u));
    out->enteringRound[16] = kRoundPair[phaseIndex][0];
    out->enteringRound[17] = kRoundPair[phaseIndex][1];

    out->playerReadyX = 0x0034u;
    out->playerReadyY = 0x0038u;
    out->enteringRoundX = 0x0030u;
    out->enteringRoundY = 0x0048u;
    return true;
}

RastanRespawnStatus Rastan_RespawnBootstrap(
    RastanRespawnEntry entry,
    RastanRespawnState *state,
    const RastanRespawnServices *services,
    RastanRespawnExecution *execution)
{
    const RastanCheckpointDef *checkpoint;
    ptrdiff_t checkpointIndex;
    uint16_t savedC035;
    uint16_t savedC068;
    uint16_t phaseClass;

    if (execution != NULL)
        memset(execution, 0, sizeof(*execution));

    if (state == NULL || services == NULL || execution == NULL)
        return fail(execution, RASTAN_RESPAWN_INVALID_ARGUMENT,
                    RASTAN_RESPAWN_SERVICE_NONE);
    if (state->phaseIndex >= RASTAN_RESPAWN_PHASE_COUNT || state->activePlayer > 1u)
        return fail(execution, RASTAN_RESPAWN_INVALID_PHASE,
                    RASTAN_RESPAWN_SERVICE_NONE);
    if (entry != RASTAN_RESPAWN_ENTRY_SAME_PHASE &&
        entry != RASTAN_RESPAWN_ENTRY_PHASE_CHANGED)
        return fail(execution, RASTAN_RESPAWN_INVALID_ARGUMENT,
                    RASTAN_RESPAWN_SERVICE_NONE);

    execution->status = RASTAN_RESPAWN_OK;

    if (entry == RASTAN_RESPAWN_ENTRY_SAME_PHASE)
    {
        if (!call_void(services->status1549, services->user,
                       RASTAN_RESPAWN_SERVICE_STATUS_1549, execution))
            return execution->status;

        if (!Rastan_BuildLivesRoundHudPlan(
                state->reserveLives, state->phaseIndex, &execution->livesRoundPlan))
            return fail(execution, RASTAN_RESPAWN_INVALID_PHASE,
                        RASTAN_RESPAWN_SERVICE_LIVES_ROUND_0AC0);
        if (services->livesRound0AC0 == NULL)
            return fail(execution, RASTAN_RESPAWN_SERVICE_MISSING,
                        RASTAN_RESPAWN_SERVICE_LIVES_ROUND_0AC0);
        if (!services->livesRound0AC0(&execution->livesRoundPlan, services->user))
            return fail(execution, RASTAN_RESPAWN_SERVICE_FAILED,
                        RASTAN_RESPAWN_SERVICE_LIVES_ROUND_0AC0);

        savedC068 = state->c068;
        savedC035 = state->c035;
        state->c068 = (uint16_t)(savedC068 & 0xFFCFu);
        state->c035 = (uint16_t)(savedC035 & 0xFFE7u);

        if (!call_void(services->gameplayHud099D, services->user,
                       RASTAN_RESPAWN_SERVICE_GAMEPLAY_HUD_099D, execution))
            return execution->status;

        state->dp28 = 0xFFFFu;
        if (!Rastan_BuildRespawnPresentation(
                state->phaseIndex, state->activePlayer, &execution->presentation))
            return fail(execution, RASTAN_RESPAWN_INVALID_PHASE,
                        RASTAN_RESPAWN_SERVICE_READY_ROUND_PRESENT);
        if (services->presentReadyRound == NULL)
            return fail(execution, RASTAN_RESPAWN_SERVICE_MISSING,
                        RASTAN_RESPAWN_SERVICE_READY_ROUND_PRESENT);
        if (!services->presentReadyRound(&execution->presentation, services->user))
            return fail(execution, RASTAN_RESPAWN_SERVICE_FAILED,
                        RASTAN_RESPAWN_SERVICE_READY_ROUND_PRESENT);

        state->c035 = savedC035;
        state->c068 = savedC068;
        state->shadow9E3E = 0x0FFFu;

        if (services->wait1EAB == NULL)
            return fail(execution, RASTAN_RESPAWN_SERVICE_MISSING,
                        RASTAN_RESPAWN_SERVICE_WAIT_1EAB);
        if (!services->wait1EAB(RASTAN_RESPAWN_WAIT_COUNT, services->user))
            return fail(execution, RASTAN_RESPAWN_SERVICE_FAILED,
                        RASTAN_RESPAWN_SERVICE_WAIT_1EAB);
        execution->samePhasePresentationRan = true;
    }

    if (!call_void(services->dcbPlayerBootstrap8B5E, services->user,
                   RASTAN_RESPAWN_SERVICE_DCB_PLAYER_8B5E, execution))
        return execution->status;
    if (!call_void(services->sectionSpecialInit41FD, services->user,
                   RASTAN_RESPAWN_SERVICE_SECTION_SPECIAL_41FD, execution))
        return execution->status;

    checkpoint = Rastan_FindCheckpoint(state->phaseIndex, state->playerX, state->playerY);
    if (checkpoint == NULL)
        return fail(execution, RASTAN_RESPAWN_CHECKPOINT_NOT_FOUND,
                    RASTAN_RESPAWN_SERVICE_NONE);

    checkpointIndex = checkpoint - g_rastanCheckpoints;
    if (checkpointIndex < 0 || checkpointIndex >= RASTAN_CHECKPOINT_COUNT)
        return fail(execution, RASTAN_RESPAWN_CHECKPOINT_NOT_FOUND,
                    RASTAN_RESPAWN_SERVICE_NONE);

    state->checkpointIndex = (uint16_t)checkpointIndex;
    state->checkpointPalettePtr = checkpoint->palettePtr;
    state->playerX = checkpoint->playerX;
    state->raw9D35 = checkpoint->playerX;
    state->playerY = checkpoint->playerY;
    state->raw9D37 = checkpoint->playerY;
    state->facing = checkpoint->face;
    state->viewX = checkpoint->viewX;
    state->viewY = checkpoint->viewY;
    state->weapon = 0u;
    state->health = 0x0030u;

    state->dpB4 = 0u;
    state->dpB6 = 0x00E0u;
    state->dpB8 = kPhaseSeed[state->phaseIndex];
    state->dpBA = 0u;
    state->dpBC = checkpoint->playerX;
    state->dp66 = 0u;
    state->raw68 = 0u;

    if (!call_void(services->fixedActivation26E6, services->user,
                   RASTAN_RESPAWN_SERVICE_FIXED_ACTIVATION_26E6, execution))
        return execution->status;

    savedC035 = state->c035;
    state->c035 = (uint16_t)(savedC035 & 0xFFE7u);
    if (!call_void(services->clearCheckpointPalette296C, services->user,
                   RASTAN_RESPAWN_SERVICE_CLEAR_PALETTE_296C, execution))
        return execution->status;

    execution->viewportCarrySet = (bool)((state->phaseIndex % 3u) != 2u);
    if (services->buildInitialViewport03C7 == NULL)
        return fail(execution, RASTAN_RESPAWN_SERVICE_MISSING,
                    RASTAN_RESPAWN_SERVICE_VIEWPORT_03C7);
    if (!services->buildInitialViewport03C7(
            state->viewX, state->viewY, execution->viewportCarrySet, services->user))
        return fail(execution, RASTAN_RESPAWN_SERVICE_FAILED,
                    RASTAN_RESPAWN_SERVICE_VIEWPORT_03C7);
    state->c035 = savedC035;

    if (services->installCheckpointPalette == NULL)
        return fail(execution, RASTAN_RESPAWN_SERVICE_MISSING,
                    RASTAN_RESPAWN_SERVICE_PALETTE_COPY);
    if (!services->installCheckpointPalette(
            checkpoint->palettePtr, RASTAN_RESPAWN_PALETTE_BYTES, services->user))
        return fail(execution, RASTAN_RESPAWN_SERVICE_FAILED,
                    RASTAN_RESPAWN_SERVICE_PALETTE_COPY);

    state->rawA8 = 0xFFFFu;
    state->raw45E3 = 0xFFFFu;
    state->raw45E7 = 0xFFFFu;
    state->raw45E9 = 0xFFFFu;
    state->raw45EB = 0xFFFFu;

    if (services->itemHudIo == NULL ||
        !Rastan_HudDefenseClear(services->itemHudIo) ||
        !Rastan_HudRingClear(services->itemHudIo) ||
        !Rastan_HudNecklaceClear(services->itemHudIo) ||
        !Rastan_HudRodClear(services->itemHudIo))
        return fail(execution, RASTAN_RESPAWN_SERVICE_FAILED,
                    RASTAN_RESPAWN_SERVICE_ITEM_HUD_CLEAR);

    phaseClass = (uint16_t)(state->phaseIndex % 3u);
    state->phaseAudioA = kPhaseAudioA[phaseClass];
    state->phaseAudioX = 0x0003u;
    state->phaseAudioTailLo = kPhaseAudioTailLo[phaseClass];
    state->phaseAudioTailHi = 0x0003u;

    if (services->phaseAudioInit030000 == NULL)
        return fail(execution, RASTAN_RESPAWN_SERVICE_MISSING,
                    RASTAN_RESPAWN_SERVICE_PHASE_AUDIO_030000);
    if (!services->phaseAudioInit030000(
            state->phaseAudioA, state->phaseAudioX, services->user))
        return fail(execution, RASTAN_RESPAWN_SERVICE_FAILED,
                    RASTAN_RESPAWN_SERVICE_PHASE_AUDIO_030000);

    if (services->publishPhaseAudioTail == NULL)
        return fail(execution, RASTAN_RESPAWN_SERVICE_MISSING,
                    RASTAN_RESPAWN_SERVICE_PHASE_AUDIO_TAIL);
    if (!services->publishPhaseAudioTail(
            state->phaseAudioTailLo, state->phaseAudioTailHi, services->user))
        return fail(execution, RASTAN_RESPAWN_SERVICE_FAILED,
                    RASTAN_RESPAWN_SERVICE_PHASE_AUDIO_TAIL);

    state->nextPc = RASTAN_RESPAWN_RETURN_PC;
    execution->status = RASTAN_RESPAWN_OK;
    execution->failedService = RASTAN_RESPAWN_SERVICE_NONE;
    return RASTAN_RESPAWN_OK;
}
