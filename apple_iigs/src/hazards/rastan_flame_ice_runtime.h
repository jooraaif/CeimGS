/*
 CeimGS - Flame and ice hazards interface

 Types and declarations for flame and ice hazards.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_FLAME_ICE_RUNTIME_H
#define RASTAN_FLAME_ICE_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "../mechanics/rastan_collision_shared.h"

enum
{
    RAST_FLAME_BURST_TYPE = 0x68,
    RAST_ICE_EMITTER_TYPE = 0x76,
    RAST_ICICLE_TYPE      = 0x78
};

typedef struct RastanFlameBurstPhase
{
    int16_t x0, x1;
    int16_t y0, y1;
    uint16_t damage0C, damage0E;
    uint16_t phase;
    bool active;
} RastanFlameBurstPhase;

typedef enum RastanIcicleStepResult
{
    RAST_ICICLE_FALLING = 0,
    RAST_ICICLE_ENTERED_SHATTER,
    RAST_ICICLE_SHATTERING,
    RAST_ICICLE_FREE
} RastanIcicleStepResult;

uint16_t Rastan_FlameBurstDelay(uint16_t rngWord);
void Rastan_FlameBurstConstructFields(RastanDcbView *v, uint16_t rngWord);
RastanFlameBurstPhase Rastan_FlameBurstAdvance(RastanDcbView *v);

void Rastan_IceEmitterConstructFields(RastanDcbView *v);
bool Rastan_IceEmitterAdvance(RastanDcbView *v);
int16_t Rastan_IceSpawnX(uint16_t rngWord);

RastanIcicleStepResult Rastan_IcicleAdvanceFall(RastanDcbView *v);
RastanShapeId Rastan_IcicleCurrentShatterShape(const RastanDcbView *v);
RastanIcicleStepResult Rastan_IcicleAdvanceShatter(RastanDcbView *v);

#endif
