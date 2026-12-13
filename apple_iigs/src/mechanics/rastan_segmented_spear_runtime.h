/*
 CeimGS - Segmented spear runtime interface

 Types and declarations for segmented spear runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SEGMENTED_SPEAR_RUNTIME_H
#define RASTAN_SEGMENTED_SPEAR_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_collision_shared.h"

/* $8212 is the shipping disabled secondary-hitbox descriptor used as Y input to $3FC1. */
enum
{
    RAST_DOWNWARD_SEGMENTED_TYPE = 0x34,
    RAST_SPEAR_R2_LEFT_TYPE      = 0x38,
    RAST_SPEAR_R2_RIGHT_TYPE     = 0x3A,
    RAST_SPEAR_R3_LEFT_TYPE      = 0x5A,

    RAST_EXTENSION_OUT = 0x00,
    RAST_EXTENSION_IN  = 0x02,
    RAST_EXTENSION_HOLD = 0x04,

    RAST_DOWNWARD_LIMIT = 0x0040,
    RAST_SPEAR_LIMIT = 0x0020
};

typedef enum RastanSpearKind
{
    RAST_SPEAR_R2_LEFT,
    RAST_SPEAR_R2_RIGHT,
    RAST_SPEAR_R3_LEFT
} RastanSpearKind;

typedef struct RastanExtensionFrame
{
    uint16_t extension;
    uint16_t action1;
    uint16_t secondaryHitboxPointer;
    bool directDamage;
} RastanExtensionFrame;

typedef struct RastanSpearRenderInfo
{
    bool extendsRight;
    RastanShapeId tipShape;
    RastanShapeId shaftShape;
    RastanShapeId baseShape;
    uint16_t shaftSpacing;
    uint16_t effectiveExtension;
    uint16_t secondaryHitboxPointer;
} RastanSpearRenderInfo;

/* $6C11 exact controller state timing. */
RastanExtensionFrame Rastan_DownwardSegmentedAdvance(
    RastanDcbView *mechanism);

/* $6D17/$6E26/$6F2D shared state skeleton with exact same-update tails. */
RastanExtensionFrame Rastan_SpearAdvance(
    RastanDcbView *spear);

RastanSpearRenderInfo Rastan_SpearRenderInfoFor(
    RastanSpearKind kind,
    uint16_t effectiveExtension);

#endif
