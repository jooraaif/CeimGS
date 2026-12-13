/*
 CeimGS - Terrain probe primitives interface

 Types and declarations for terrain probe primitives.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_TERRAIN_PRIMITIVES_H
#define RASTAN_TERRAIN_PRIMITIVES_H

#include <stdint.h>

#include "rastan_terrain_classifier.h"

typedef uint16_t (*RastanTerrainReadWord24Fn)(
    uint32_t address24,
    void *user);

typedef struct RastanTerrainMemory
{
    RastanTerrainReadWord24Fn readWord24;
    void *user;
} RastanTerrainMemory;

/*
 * Exact resident primitive $02:368C.
 *
 * xShift/yShift represent the temporary modifications $A2C9 makes to direct
 * page probe origin $4A/$4C around calls to $368C.
 */
RastanTerrain368CResult Rastan_TerrainPrimitive368C(
    const RastanTerrainProbeSetup *setup,
    int16_t xShift,
    int16_t yShift,
    const RastanTerrainMemory *memory);

/* Exact resident vertical/clearance primitive $02:37B1. */
int16_t Rastan_TerrainProbe37B1(
    const RastanTerrainProbeSetup *setup,
    int16_t inputA,
    const RastanTerrainMemory *memory);


/*
 * Exact primitive entry with caller-supplied X register.
 * Needed by shipping projectile callers such as $22, which use -3/+3 rather
 * than the $A2C9-specific -4/+2 forms.
 */
uint16_t Rastan_TerrainPrimitive36F9WithX(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    int16_t xParameter,
    const RastanTerrainMemory *memory);

uint16_t Rastan_TerrainPrimitive3750WithX(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    int16_t xParameter,
    const RastanTerrainMemory *memory);

/* Exact `$36F9` call form used by $A2C9: X=$FFFC. */
uint16_t Rastan_TerrainPrimitive36F9(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    const RastanTerrainMemory *memory);

/* Exact `$3750` call form used by $A2C9: X=$0002. */
uint16_t Rastan_TerrainPrimitive3750(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    const RastanTerrainMemory *memory);

/*
 * Adapter context/functions that plug the exact primitive implementation into
 * Rastan_ClassifyGroundA2C9().
 */
typedef struct RastanTerrainPrimitiveOpsContext
{
    RastanTerrainMemory memory;
} RastanTerrainPrimitiveOpsContext;

RastanTerrain368CResult Rastan_TerrainPrimitiveSurfaceAdapter(
    const RastanTerrainProbeSetup *setup,
    int16_t xShift,
    int16_t yShift,
    void *user);

uint16_t Rastan_TerrainPrimitive36F9Adapter(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    void *user);

uint16_t Rastan_TerrainPrimitive3750Adapter(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    void *user);

RastanTerrainProbeOps Rastan_TerrainPrimitiveProbeOps(
    RastanTerrainPrimitiveOpsContext *context);

#endif

