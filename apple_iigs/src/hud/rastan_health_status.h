/*
 CeimGS - Player health status interface

 Types and declarations for player health status.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_HEALTH_STATUS_H
#define RASTAN_HEALTH_STATUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "progression/rastan_scoreboard.h"

/* Shipping RASTAN1 bank-$02 owners restored by Pass112/Pass177. */
enum
{
    RASTAN_HEALTH_BAR_PC = 0x1804u,
    RASTAN_POST_STATUS_PC = 0x359Du,
    RASTAN_HEALTH_PULSE_PC = 0x35B0u,
    RASTAN_HEALTH_PULSE_BLIT_PC = 0x35E9u,
    RASTAN_HEALTH_MAX = 48u,
    RASTAN_HEALTH_BAR_ROWS = 8u,
    RASTAN_HEALTH_BAR_MAX_WRITES = 200u
};

#define RASTAN_HEALTH_PULSE_ART_A UINT32_C(0xE08449)
#define RASTAN_HEALTH_PULSE_ART_B UINT32_C(0xE084C9)
#define RASTAN_HEALTH_PULSE_DST   UINT32_C(0xE19310)
#define RASTAN_HEALTH_PULSE_C068_MASK UINT16_C(0xFFCF)
#define RASTAN_HEALTH_WAVE_A      UINT16_C(0xE024)
#define RASTAN_HEALTH_WAVE_Y      UINT16_C(0xFD05)

/* One exact SHR write produced by $1804. width is 1 or 2 bytes. */
typedef struct RastanHealthBarWrite
{
    uint32_t address24;
    uint16_t value;
    uint8_t width;
} RastanHealthBarWrite;

typedef struct RastanHealthBarPlan
{
    bool valid;
    bool redraw;
    bool lowHealthBlankFlash;
    uint16_t logicalHealth;
    uint16_t displayedHealth;
    size_t writeCount;
    RastanHealthBarWrite writes[RASTAN_HEALTH_BAR_MAX_WRITES];
} RastanHealthBarPlan;

typedef struct RastanHealthPulseBlitPlan
{
    bool emitted;
    uint32_t sourceAddress24;
    uint32_t destinationAddress24;
    uint16_t rows;
    uint16_t bytesPerRow;
    uint16_t sourceStride;
    uint16_t destinationStride;
    uint16_t c068Mask;
} RastanHealthPulseBlitPlan;

typedef struct RastanHealthWaveRequest
{
    bool emitted;
    uint16_t a;
    uint16_t x;
    uint16_t y;
} RastanHealthWaveRequest;

typedef struct RastanHealthStatusState
{
    uint16_t health;       /* $02:2BB1 */
    uint16_t healthCache;  /* DP $46 */
    uint16_t pulseState;   /* DP $9E */
    RastanScoreboardState scoreboard; /* DP $58..$62 + $2A3D */
} RastanHealthStatusState;

typedef struct RastanHealthStatusOutput
{
    RastanHealthBarPlan healthBar;
    RastanScoreboardRefreshResult scoreboard;
    RastanHealthPulseBlitPlan pulseBlit;
    RastanHealthWaveRequest waveRequest;
    uint16_t pulseStateBefore;
    uint16_t pulseStateAfter;
} RastanHealthStatusOutput;

/* Exact state/output model of $02:1804. */
void Rastan_HealthBarStep(
    RastanHealthStatusState *state,
    uint16_t frameCounter,
    RastanHealthBarPlan *plan);

/* Exact normal post-frame composition at $02:359D..$35AF. */
void Rastan_HealthStatusStep(
    RastanHealthStatusState *state,
    uint16_t frameCounter,
    RastanHealthStatusOutput *output);

#endif
