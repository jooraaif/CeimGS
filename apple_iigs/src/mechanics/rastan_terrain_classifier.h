/*
 CeimGS - Terrain classification interface

 Types and declarations for terrain classification.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_TERRAIN_CLASSIFIER_H
#define RASTAN_TERRAIN_CLASSIFIER_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Exact register-level result of resident primitive $03:368C.
 *
 * `word` is A on return.
 * `carrySet` is the CPU carry state on return.
 *
 * They are intentionally stored separately. $36C3 tests the (possibly
 * half-cell-adjusted) first word and returns it immediately if solid.
 * Only if that comparison is carry-clear does $368C read the second word
 * and OR in the first raw tile after its final CMP. See T.14b.
 */
typedef struct RastanTerrain368CResult
{
    uint16_t word;
    bool carrySet;
} RastanTerrain368CResult;

/*
 * Probe scratch values established by each caller before entering $A2C9/$368C.
 *
 * These names deliberately preserve the raw direct-page lanes used by the
 * shipping helpers rather than assigning unproven map semantics.
 */
typedef struct RastanTerrainProbeSetup
{
    int16_t anchorX; /* caller value corresponding to dp $4A */
    int16_t anchorY; /* caller value corresponding to dp $4C */

    int16_t raw50;
    int16_t raw52;
    int16_t raw54;
    int16_t raw56;
} RastanTerrainProbeSetup;

/*
 * Host backend for the three shipping primitives consumed by $A2C9.
 *
 * surface368C:
 *   Execute the semantic equivalent of $03:368C after temporary x/y shifts
 *   have been applied to the caller's dp $4A/$4C probe origin.
 *
 * clearance36F9 / clearance3750:
 *   Return A from the exact resident helper. $A2C9 tests only whether A is
 *   zero/nonzero; the backend still returns the raw word so no information is
 *   normalized away.
 */
typedef RastanTerrain368CResult (*RastanTerrainSurface368CFn)(
    const RastanTerrainProbeSetup *setup,
    int16_t xShift,
    int16_t yShift,
    void *user);

typedef uint16_t (*RastanTerrainClearanceFn)(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    void *user);

typedef struct RastanTerrainProbeOps
{
    RastanTerrainSurface368CFn surface368C;

    /* Shipping $36F9, called by the negative-selector branch with X=$FFFC. */
    RastanTerrainClearanceFn clearance36F9;

    /* Shipping $3750, called by the nonnegative-selector branch with X=$0002. */
    RastanTerrainClearanceFn clearance3750;

    void *user;
} RastanTerrainProbeOps;

typedef enum RastanGroundClass
{
    /*
     * Names describe the mechanically proven consumer effect shared by the
     * resident ground-controller family.
     */
    RAST_GROUND_REVERSE    = 0,
    RAST_GROUND_ADVANCE    = 1,
    RAST_GROUND_STEP_UP    = 2,
    RAST_GROUND_LEDGE_DROP = 3,
    RAST_GROUND_LEAP       = 4
} RastanGroundClass;

typedef struct RastanGroundClassResult
{
    uint16_t a; /* exact A returned by $A2C9: 0..4 */
    uint16_t y; /* meaningful for class 2: exactly 1 or 2 */
} RastanGroundClassResult;

/*
 * Exact control-flow reconstruction of resident helper $03:A2C9.
 *
 * `selectorWord` is the A value stored to $A3A5 on entry. For resident
 * $02/$1E/$26/$20 callers, shipping computes it as:
 *
 *     XTRA1 ^ $8000
 *
 * Do not replace this with an inferred "left/right" boolean.
 */
RastanGroundClassResult Rastan_ClassifyGroundA2C9(
    uint16_t selectorWord,
    const RastanTerrainProbeSetup *setup,
    const RastanTerrainProbeOps *ops);

/* Exact common resident caller transformation seen at $9D9C/$A416/$A947/$B0BB. */
uint16_t Rastan_GroundSelectorFromXtra1(uint16_t xtra1);

#endif
