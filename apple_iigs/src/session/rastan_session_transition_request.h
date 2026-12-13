/*
 CeimGS - Session transition requests interface

 Types and declarations for session transition requests.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SESSION_TRANSITION_REQUEST_H
#define RASTAN_SESSION_TRANSITION_REQUEST_H

#include <stdbool.h>
#include <stdint.h>

enum
{
    RAST_SESSION_TRANSITION_REQUEST_DP = 0x48,
    RAST_ATTRACT_TIMEOUT_FRAME = 0x0578
};

typedef enum RastanSessionTransitionRoute
{
    RAST_SESSION_CONTINUE_FRAME = 0,
    RAST_SESSION_ENTER_HIGH_LEVEL_TRANSITION = 1
} RastanSessionTransitionRoute;

/* Retail arithmetic is literal 16-bit INC/DEC wrapping. */
uint16_t Rastan_SessionTransitionReset(void);
uint16_t Rastan_SessionTransitionRequestAutomatic(uint16_t requestWord);
uint16_t Rastan_SessionTransitionRequestInterrupt(uint16_t requestWord);

bool Rastan_SessionTransitionPending(uint16_t requestWord);
bool Rastan_SessionTransitionIsInterrupt(uint16_t requestWord);
RastanSessionTransitionRoute Rastan_SessionTransitionFrameRoute(uint16_t requestWord);

/* Exact $9B95 ordering: optional DEC first, timeout INC second. */
uint16_t Rastan_SessionTransitionAttractControlStep(uint16_t requestWord,
                                                        bool inputObserved,
                                                        uint16_t frameCounter);

bool Rastan_SessionTransitionIsResetPc(uint16_t pc);
bool Rastan_SessionTransitionIsIncrementPc(uint16_t pc);
bool Rastan_SessionTransitionIsDecrementPc(uint16_t pc);
bool Rastan_SessionTransitionIsObserverPc(uint16_t pc);

#endif
