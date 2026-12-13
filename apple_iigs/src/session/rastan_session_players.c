/*
 CeimGS - Session player state

 Reconstruct native player selection and session player-state management.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

/* Released $196B..$19E9 player lanes, shared by the synchronous controller
 * and the production Windows controller's asynchronous presentation waits. */
#include "rastan_session_transition.h"
#include "progression/rastan_lives.h"

/* Two-player mode alternates a single live world between saved player
 * records. Each record keeps position, phase, score, reserves and credits;
 * it is not a second concurrently controlled DCB. */
static void save_active_player(RastanSessionTransitionState *state)
{
    RastanSavedPlayerState *dst = &state->saved[state->activePlayer & 1u];
    dst->playerX = state->playerX;
    dst->playerY = state->playerY;
    dst->phaseIndex = state->phaseIndex;
    dst->reserveLives = state->reserveLives;
    dst->credits = state->credits;
    dst->extraLifeProgress = state->extraLifeProgress;
    dst->scoreLow = state->scoreLow;
    dst->scoreHigh = state->scoreHigh;
}

static void restore_player(RastanSessionTransitionState *state,
                           uint16_t player)
{
    const RastanSavedPlayerState *src = &state->saved[player & 1u];
    state->activePlayer = player & 1u;
    state->reserveLives = src->reserveLives;
    state->playerX = src->playerX;
    state->playerY = src->playerY;
    state->credits = src->credits;
    state->extraLifeProgress = src->extraLifeProgress;
    state->scoreLow = src->scoreLow;
    state->scoreHigh = src->scoreHigh;
}

RastanSessionTransitionResult Rastan_SessionSelectAfterDeath(
    RastanSessionTransitionState *state)
{
    int16_t reserves[2];
    int selected;
    uint16_t oldPhase;
    if (!Rastan_IsTwoPlayerMode(state->playerMode))
        return RASTAN_SESSION_TRANSITION_RESPAWN_SAME_PHASE;
    save_active_player(state);
    reserves[0] = state->saved[0].reserveLives;
    reserves[1] = state->saved[1].reserveLives;
    selected = Rastan_SelectPlayerAfterDeath(state->activePlayer, reserves);
    if (selected < 0)
        return RASTAN_SESSION_TRANSITION_RETURN_FRONTEND;
    oldPhase = state->phaseIndex;
    restore_player(state, (uint16_t)selected);
    state->phaseIndex = state->saved[state->activePlayer].phaseIndex;
    /* A turn switch inside the same phase can use the existing phase
     * resources. Changing phase requests the normal resource rebuild
     * before the incoming player's checkpoint is presented. */
    if (state->phaseIndex == oldPhase)
        return RASTAN_SESSION_TRANSITION_RESPAWN_SAME_PHASE;
    state->phaseAuxState = 1u;
    return RASTAN_SESSION_TRANSITION_RESPAWN_PHASE_CHANGED;
}
