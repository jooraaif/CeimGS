/*
 CeimGS - Resident mechanism runtime interface

 Types and declarations for resident mechanism runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RESIDENT_MECHANISM_RUNTIME_H
#define RASTAN_RESIDENT_MECHANISM_RUNTIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_collision_shared.h"

/* $8212 is the shipping disabled secondary-hitbox descriptor used as Y input to $3FC1. */
enum
{
    RAST_SEGMENTED_FIRE_VISUAL_TYPE = 0x1C,
    RAST_SLIDING_WALL_TYPE          = 0x32,
    RAST_PULSING_FLAME_TYPE         = 0x3C,

    RAST_PULSING_FLAME_DAMAGE = 12
};

typedef struct RastanDrawPose
{
    int16_t x;
    int16_t y;
    RastanShapeId shape;
} RastanDrawPose;

typedef struct RastanSlidingWallPose
{
    int16_t drawX;
    int16_t drawY;
    int16_t collisionX;
    int16_t collisionY;
    uint16_t copies;
    uint16_t spacing;
    RastanShapeId shape;
    uint16_t secondaryHitboxPointer;
} RastanSlidingWallPose;

typedef struct RastanPulsingFlamePose
{
    int16_t x;
    int16_t y;
    RastanShapeId shape;
    uint16_t effectiveExtent;
    uint16_t secondaryHitboxPointer;
    uint16_t damage;
} RastanPulsingFlamePose;

/* $6A78. Returns number of poses written (at most capacity). */
size_t Rastan_SegmentedFireAdvance(
    RastanDcbView *visual,
    RastanDrawPose *poses,
    size_t capacity);

/* $6B01 exact three-state wall controller. */
RastanSlidingWallPose Rastan_SlidingWallAdvance(
    RastanDcbView *wall);

/*
 * $703C exact three-state pulsing-flame controller.
 * `rngWord` is consumed only when the controller needs a new target extent.
 */
RastanPulsingFlamePose Rastan_PulsingFlameAdvance(
    RastanDcbView *flame,
    uint16_t rngWord);

uint16_t Rastan_PulsingFlameTarget(uint16_t rngWord);

#endif
