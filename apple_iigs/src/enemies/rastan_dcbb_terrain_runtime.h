/*
 CeimGS - Climbing warrior terrain interaction interface

 Types and declarations for climbing warrior terrain interaction.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBB_TERRAIN_RUNTIME_H
#define RASTAN_DCBB_TERRAIN_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_dcbb_movement_runtime.h"
#include "../mechanics/rastan_terrain_primitives.h"

enum
{
    RAST_DCBB_VERTICAL_PROBE_ADDR = 0x37B1
};

/* Exact caller setup `$F967` used by `$FA63`. */
RastanTerrainProbeSetup Rastan_DcbbBuildGroundProbeF967(
    const RastanDcbView *fighter);

/* Exact direct/rope setup `$F99A`. */
RastanTerrainProbeSetup Rastan_DcbbBuildDirectProbeF99A(
    const RastanDcbView *fighter);

/* Exact jump-clearance setup `$FC32`. */
RastanTerrainProbeSetup Rastan_DcbbBuildClearanceProbeFC32(
    const RastanDcbView *fighter);

/* Exact resident `$37B1`: returns either input A or zero. */
int16_t Rastan_DcbbProbe37B1(
    const RastanTerrainProbeSetup *setup,
    int16_t inputA,
    const RastanTerrainMemory *memory);

/* Exact DCBB `$FC59`: returns raw `$1000` or zero. */
uint16_t Rastan_DcbbRopeSampleFC59(
    const RastanTerrainProbeSetup *setup,
    const RastanTerrainMemory *memory);

/* Exact DCBB `$FA63`, including result 5 for rope. */
RastanGroundClassResult Rastan_DcbbClassifyGroundFA63(
    uint16_t selectorWord,
    const RastanTerrainProbeSetup *setup,
    const RastanTerrainMemory *memory);

/* Exact `$F4CD` caller-visible outcome including internal detach side. */
RastanDcbbRopeContinuity Rastan_DcbbRopeContinuityF4CD(
    const RastanDcbView *fighter,
    const RastanTerrainMemory *memory);

#endif
