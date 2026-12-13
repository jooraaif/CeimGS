/*
 CeimGS - Resident fish runtime interface

 Types and declarations for resident fish runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RESIDENT_FISH_RUNTIME_H
#define RASTAN_RESIDENT_FISH_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_resident_fish.h"

typedef struct RastanFishPose
{
    int16_t x;
    int16_t y;
    uint16_t shape;
} RastanFishPose;

typedef enum RastanFishUpdateResult
{
    RAST_FISH_UPDATE_DELAY = 0,
    RAST_FISH_UPDATE_POSE
} RastanFishUpdateResult;

typedef enum RastanFishHitOutcome
{
    RAST_FISH_HIT_NONE = 0,
    RAST_FISH_HIT_CONVERT_TO_IMPACT
} RastanFishHitOutcome;

enum
{
    RAST_FISH_CONSTRUCTOR_ENTRY_ADDR = 0x5EEE,
    RAST_FISH_CONSTRUCTOR_RANDOM_ADDR = 0x5EF8,
    RAST_FISH_CONSTRUCTOR_ALLOC_ADDR = 0x5F01,
    RAST_FISH_HANDLER_ADDR = 0x73A6,
    RAST_FISH_ACTION_TABLE_ADDR = 0x73AC,
    RAST_FISH_COMMON_POSE_ADDR = 0x764E,
    RAST_FISH_HIT_ADDR = 0x7666
};

RastanDcbIndex Rastan_FishConstruct(
    int16_t anchorX,
    int16_t anchorY,
    uint16_t travelExtent,
    uint16_t rngWord);

RastanFishUpdateResult Rastan_FishAdvance(
    RastanDcbView *fish,
    RastanFishPose *pose);

RastanFishHitOutcome Rastan_FishClassifyHit(uint16_t collisionReturn);
uint16_t Rastan_FishKillScoreUnits(void);

#endif
