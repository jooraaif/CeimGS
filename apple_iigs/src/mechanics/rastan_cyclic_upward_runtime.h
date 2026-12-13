/*
 CeimGS - Cyclic upward mechanisms interface

 Types and declarations for cyclic upward mechanisms.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CYCLIC_UPWARD_RUNTIME_H
#define RASTAN_CYCLIC_UPWARD_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_collision_shared.h"

/* $8212 is the shipping disabled secondary-hitbox descriptor used as Y input to $3FC1. */
enum
{
    RAST_CYCLIC_TILED_BARRIER_TYPE = 0x1A,
    RAST_UPWARD_SEGMENTED_TYPE = 0x64,
    RAST_CYCLIC_EVENT_VALUE = 0x11AC
};

typedef struct RastanCyclicBarrierFrame
{
    uint16_t renderExtent;
    bool eventTriggered;
    uint16_t eventValue;
    uint16_t secondaryHitboxPointer;
} RastanCyclicBarrierFrame;

typedef struct RastanUpwardSegmentedFrame
{
    uint16_t extension;
    bool collisionActive;
    uint16_t secondaryHitboxPointer;
    /* Dynamic collision record $7BE7 (+$0E): rise $30, retract $0C. */
    uint16_t contactDamage;
} RastanUpwardSegmentedFrame;

/* $68FA exact four-state controller-local behavior. */
RastanCyclicBarrierFrame Rastan_CyclicBarrierAdvance(
    RastanDcbView *barrier);

/* $7AE3 exact three-state controller-local behavior. */
RastanUpwardSegmentedFrame Rastan_UpwardSegmentedAdvance(
    RastanDcbView *mechanism);

#endif
