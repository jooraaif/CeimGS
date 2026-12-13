/*
 CeimGS - Serpent terrain interaction interface

 Types and declarations for serpent terrain interaction.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SNAKE_TERRAIN_RUNTIME_H
#define RASTAN_SNAKE_TERRAIN_RUNTIME_H

#include "rastan_snake_runtime.h"
#include "../mechanics/rastan_terrain_classifier.h"
#include "../mechanics/rastan_terrain_primitives.h"

typedef enum RastanSnakeTerrainStep
{
    RAST_SNAKE_TERRAIN_NOT_USED = 0,
    RAST_SNAKE_TERRAIN_GROUND_CLASSIFIED,
    RAST_SNAKE_TERRAIN_LANDING_PROBED,
    RAST_SNAKE_TERRAIN_LOCAL_MOTION_ONLY
} RastanSnakeTerrainStep;

/* Exact DCBSKEL helper $EFBF caller record. */
RastanTerrainProbeSetup Rastan_SnakeTerrainProbeSetup(
    const RastanDcbView *snake);

/*
 * Exact shipping selector at $EC68..$EC73:
 *
 *     LDA XTRA1,X
 *     EOR #$8000
 *     JSR $A2C9
 */
uint16_t Rastan_SnakeTerrainSelector(const RastanDcbView *snake);

/*
 * Execute one Snake motion update with real terrain-derived inputs.
 *
 * Ground $02:
 *   $EFBF -> XTRA1^$8000 -> $A2C9 -> existing controller
 *
 * Ledge continuation $0A:
 *   $EFBF -> direct $368C -> existing controller
 *
 * rawDp0E is exact because $EFBF executes STZ $52 and $368C copies $52 to $0E.
 */
RastanSnakeTerrainStep Rastan_SnakeAdvanceWithTerrain(
    RastanDcbView *snake,
    const RastanTerrainProbeOps *groundOps,
    const RastanTerrainMemory *memory);

#endif
