/*
 CeimGS - Chimera terrain interaction interface

 Types and declarations for chimera terrain interaction.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CHIMERA_TERRAIN_RUNTIME_H
#define RASTAN_CHIMERA_TERRAIN_RUNTIME_H

#include <stdbool.h>

#include "rastan_chimera_runtime.h"
#include "../mechanics/rastan_resident_ground_terrain.h"

typedef enum RastanChimeraTerrainStep
{
    RAST_CHIMERA_TERRAIN_NOT_USED = 0,
    RAST_CHIMERA_TERRAIN_GROUND_CLASSIFIED,
    RAST_CHIMERA_TERRAIN_LANDING_PROBED,
    RAST_CHIMERA_TERRAIN_LOCAL_MOTION_ONLY
} RastanChimeraTerrainStep;

/*
 * Execute one Chimera motion update with real reconstructed terrain inputs.
 *
 * Ground state $02:
 *   exact resident probe setup -> exact primitives -> exact $A2C9 -> controller
 *
 * Ledge state $0A:
 *   exact resident setup -> direct $368C -> controller
 *
 * Other movement states consume no terrain result in their current local
 * arithmetic and are advanced directly.
 *
 * Attack state $00 is intentionally not advanced here.
 */
RastanChimeraTerrainStep Rastan_ChimeraAdvanceWithTerrain(
    RastanDcbView *chimera,
    const RastanTerrainProbeOps *groundOps,
    const RastanTerrainMemory *memory);

#endif
