/*
 CeimGS - Environmental hazard definitions

 Native hazard types and shared constants.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_HAZARDS_H
#define RASTAN_HAZARDS_H

#include "../dcb/rastan_dcb_runtime.h"

enum
{
    /* Shipping $03:6458/$648F falling-rock framework. */
    RAST_DCB_ROCK_EMITTER         = 0x12,
    RAST_DCB_SCRIPTED_ROCK        = 0x14,

    /* Compatibility names retained for earlier reconstruction users. */
    RAST_DCB_DELAYED_HAZARD       = RAST_DCB_ROCK_EMITTER,
    RAST_DCB_MOVING_HAZARD        = RAST_DCB_SCRIPTED_ROCK,

    RAST_DCB_CYCLIC_BARRIER       = 0x1A,
    RAST_DCB_MUDDY_WATER          = 0x42,
    RAST_DCB_FLOATING_ROCK        = 0x44,
    RAST_DCB_BOULDER              = 0x46,
    RAST_DCB_FISH                 = 0x48,
    RAST_DCB_EXTENDING_SPEAR      = 0x5A,
    RAST_DCB_FIRE_PROJECTILE      = 0x68
};

typedef struct RastanMovingHazardConfig
{
    RastanShapeId shape;
    uint16_t motionMode;
} RastanMovingHazardConfig;

typedef struct RastanRockEmitterConfig
{
    RastanShapeId shape;
    uint16_t motionMode;
    uint16_t reloadInterval;   /* shipping XTRA1 */
    uint16_t initialCountdown; /* shipping XTRA2 */
} RastanRockEmitterConfig;

RastanDcbIndex Rastan_SpawnMovingHazard(
    int16_t x, int16_t y, RastanMovingHazardConfig config);

/* Exact semantic form of shipping type $12. */
RastanDcbIndex Rastan_SpawnRockEmitter(
    int16_t x, int16_t y, RastanRockEmitterConfig config);

/*
 * Compatibility wrapper.  Unlike the old reconstruction, delay is stored in
 * XTRA1/XTRA2, not DCBTIMER, and the emitter persists after each spawn.
 */
RastanDcbIndex Rastan_SpawnDelayedHazard(
    int16_t x, int16_t y, uint16_t delay, RastanMovingHazardConfig config);

#endif
