/*
 CeimGS - Fire Sword projectile dispatch interface

 Types and declarations for fire sword projectile dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_FIRE_SWORD_PROJECTILE_SCHEDULER_H
#define RASTAN_FIRE_SWORD_PROJECTILE_SCHEDULER_H

#include <stdint.h>

#include "../dcb/rastan_dcb_runtime.h"
#include "../mechanics/rastan_terrain_primitives.h"
#include "rastan_fire_sword_projectile_runtime.h"

typedef enum RastanFireSwordScheduledResult
{
    RAST_FIRE_SWORD_SCHEDULED_UNSUPPORTED = 0,
    RAST_FIRE_SWORD_SCHEDULED_MOVED,
    RAST_FIRE_SWORD_SCHEDULED_IMPACT,
    RAST_FIRE_SWORD_SCHEDULED_EXPIRED
} RastanFireSwordScheduledResult;

typedef void (*RastanFireSwordSubmitShapeFn)(
    RastanDcbIndex dcb,
    uint16_t shape,
    int16_t x,
    int16_t y,
    const RastanDcbView *projectile,
    void *user);

typedef struct RastanFireSwordSchedulerContext
{
    RastanTerrainMemory terrain;
    RastanFireSwordSubmitShapeFn submitShape;
    void *shapeUser;
} RastanFireSwordSchedulerContext;

/* Exact direct-page terrain setup established by shipping $02:8AA0..$8AC4. */
RastanTerrainProbeSetup Rastan_FireSwordBuildTerrainProbe(
    const RastanDcbView *projectile);

RastanFireSwordScheduledResult Rastan_FireSwordScheduledStep(
    RastanDcbIndex dcb,
    RastanFireSwordSchedulerContext *ctx);

#endif
