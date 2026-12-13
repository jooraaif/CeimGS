/*
 CeimGS - Stage motion runtime interface

 Types and declarations for stage motion runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_STAGE_MOTION_RUNTIME_H
#define RASTAN_STAGE_MOTION_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_collision_shared.h"

/* $8212 is the shipping disabled secondary-hitbox descriptor used as Y input to $3FC1. */
enum
{
    RAST_MUDDY_WATER_TYPE = 0x42,
    RAST_FLOATING_ROCK_TYPE = 0x44,
    RAST_OSCILLATING_BOULDER_TYPE = 0x46,

    RAST_STAGE_MOTION_PAUSE_INNER = 0x00,
    RAST_STAGE_MOTION_OUTWARD     = 0x02,
    RAST_STAGE_MOTION_PAUSE_OUTER = 0x04,
    RAST_STAGE_MOTION_INWARD      = 0x06,

    RAST_FLOATING_ROCK_LIMIT = 0x1000,
    RAST_BOULDER_LIMIT       = 0x1C00,

};

typedef struct RastanStageMotionPose
{
    int16_t x;
    int16_t y;
    RastanShapeId shape;
    uint16_t displacementPixels;
    uint16_t secondaryHitboxPointer;
    bool collisionActive;
} RastanStageMotionPose;

/* $5E1C: RNG & 6 seeds STEP1. */
uint16_t Rastan_MuddyWaterSeed(uint16_t rngWord);

/*
 * $7194: returns the shape selected by the pre-update STEP1 value and applies
 * the shipping +2/wrap update to STEP1.
 */
RastanShapeId Rastan_MuddyWaterAdvance(RastanDcbView *water);

/*
 * $5E42/$5EAC rejection loop accepts (RNG & $01FF) only when >= $0080.
 * The accepted value is stored directly as XTRA1.
 */
bool Rastan_StageMotionSpeedCandidate(uint16_t rngWord, uint16_t *speedOut);

/*
 * Executable constructor-local translations. `acceptedSpeed` is the value
 * already accepted by the shipping rejection loop; `phaseWord` is the second
 * RNG word used for pause count / initial phase.
 */
RastanDcbIndex Rastan_FloatingRockConstruct(
    int16_t x, int16_t y, uint16_t acceptedSpeed,
    uint16_t phaseWord, RastanShapeId shape);

RastanDcbIndex Rastan_OscillatingBoulderConstruct(
    int16_t x, int16_t y, uint16_t acceptedSpeed,
    uint16_t phaseWord, RastanShapeId shape);

/*
 * $71C8: type $44 moves horizontally (+X) and always reaches collision.
 * $72A8: type $46 moves vertically (-Y); zero displacement skips collision.
 */
RastanStageMotionPose Rastan_FloatingRockAdvance(RastanDcbView *rock);
RastanStageMotionPose Rastan_OscillatingBoulderAdvance(RastanDcbView *rock);

#endif
