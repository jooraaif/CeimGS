/*
 CeimGS - Session transition requests

 Prepare and route native requests for game state transitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_session_transition_request.h"

#include <stddef.h>

static const uint16_t g_resetPcs[] = { 0x8B99u };
static const uint16_t g_incrementPcs[] = {
    0x02D0u, 0x93B2u, 0x93CFu, 0x93ECu, 0x9BFBu
};
static const uint16_t g_decrementPcs[] = { 0x9B9Au };
static const uint16_t g_observerPcs[] = { 0x0361u, 0x0598u };

static bool contains_pc(const uint16_t *pcs, size_t count, uint16_t pc)
{
    size_t i;
    for (i = 0; i < count; ++i)
        if (pcs[i] == pc)
            return true;
    return false;
}

uint16_t Rastan_SessionTransitionReset(void)
{
    return 0u;
}

uint16_t Rastan_SessionTransitionRequestAutomatic(uint16_t requestWord)
{
    return (uint16_t)(requestWord + 1u);
}

uint16_t Rastan_SessionTransitionRequestInterrupt(uint16_t requestWord)
{
    return (uint16_t)(requestWord - 1u);
}

bool Rastan_SessionTransitionPending(uint16_t requestWord)
{
    return requestWord != 0u;
}

bool Rastan_SessionTransitionIsInterrupt(uint16_t requestWord)
{
    return (int16_t)requestWord < 0;
}

RastanSessionTransitionRoute Rastan_SessionTransitionFrameRoute(uint16_t requestWord)
{
    return requestWord == 0u
        ? RAST_SESSION_CONTINUE_FRAME
        : RAST_SESSION_ENTER_HIGH_LEVEL_TRANSITION;
}

uint16_t Rastan_SessionTransitionAttractControlStep(uint16_t requestWord,
                                                        bool inputObserved,
                                                        uint16_t frameCounter)
{
    if (inputObserved)
        requestWord = Rastan_SessionTransitionRequestInterrupt(requestWord);
    if (frameCounter == RAST_ATTRACT_TIMEOUT_FRAME)
        requestWord = Rastan_SessionTransitionRequestAutomatic(requestWord);
    return requestWord;
}

bool Rastan_SessionTransitionIsResetPc(uint16_t pc)
{
    return contains_pc(g_resetPcs, sizeof(g_resetPcs) / sizeof(g_resetPcs[0]), pc);
}

bool Rastan_SessionTransitionIsIncrementPc(uint16_t pc)
{
    return contains_pc(g_incrementPcs, sizeof(g_incrementPcs) / sizeof(g_incrementPcs[0]), pc);
}

bool Rastan_SessionTransitionIsDecrementPc(uint16_t pc)
{
    return contains_pc(g_decrementPcs, sizeof(g_decrementPcs) / sizeof(g_decrementPcs[0]), pc);
}

bool Rastan_SessionTransitionIsObserverPc(uint16_t pc)
{
    return contains_pc(g_observerPcs, sizeof(g_observerPcs) / sizeof(g_observerPcs[0]), pc);
}
