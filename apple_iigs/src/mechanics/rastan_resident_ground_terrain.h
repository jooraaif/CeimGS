/*
 CeimGS - Resident ground terrain interface

 Types and declarations for resident ground terrain.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RESIDENT_GROUND_TERRAIN_H
#define RASTAN_RESIDENT_GROUND_TERRAIN_H

#include <stdbool.h>
#include <stdint.h>

#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_terrain_classifier.h"
#include "rastan_terrain_primitives.h"

/*
 * Exact caller-local setup records used before resident $A2C9.
 *
 * Proven resident classes:
 *   $02 common green warrior
 *   $1E sword warrior
 *   $20 Many Armed Bug
 *   $26 Chimera/Kemmler
 */
RastanTerrainProbeSetup Rastan_ResidentGroundProbeSetup(
    const RastanDcbView *actor);

/*
 * Exact resident caller composition:
 *
 *   setup fields
 *   selector = XTRA1 ^ $8000
 *   -> $A2C9
 */
RastanGroundClassResult Rastan_ResidentGroundClassify(
    const RastanDcbView *actor,
    const RastanTerrainProbeOps *ops);

/*
 * Exact direct $368C probe used by ledge/fall states.
 *
 * `rawDp0E` is the caller's raw $52 lane copied to direct-page $0E on entry to
 * $368C. The primitive does not overwrite $0E.
 */
typedef struct RastanResidentLandingProbe
{
    RastanTerrain368CResult terrain;
    int16_t rawDp0E;
} RastanResidentLandingProbe;

RastanResidentLandingProbe Rastan_ResidentLanding368C(
    const RastanDcbView *actor,
    const RastanTerrainMemory *memory);

#endif
