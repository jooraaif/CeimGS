/*
 CeimGS - Post-boss progression interface

 Types and declarations for post-boss progression.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_POST_BOSS_RUNTIME_H
#define RASTAN_POST_BOSS_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_progression.h"

enum
{
    RAST_POST_BOSS_DELAY_TICKS = 0x003C
};

typedef struct RastanPostBossAdvance
{
    bool expired;
    uint16_t remainingTicks;
} RastanPostBossAdvance;

/* Shipping resident constructor $03:4520. */
RastanDcbIndex Rastan_PostBossDelaySpawn(void);

/*
 * Shipping handler $03:452D.
 *
 * Exactly one STEP1 decrement is performed. Only the 1 -> 0 transition
 * advances progression.
 */
RastanPostBossAdvance Rastan_PostBossDelayAdvance(
    RastanDcbView *delay,
    uint16_t *phaseIndex,
    int16_t *phaseAuxState);

/* Byte-audit ownership counts for resident $4520 in DCB1..DCB4. */
extern const uint8_t g_rastanPostBossSpawnCallCount[4];

#endif
