/*
 CeimGS - Shared DCBSKEL routines interface

 Types and declarations for shared dcbskel routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBSKEL_SHARED_H
#define RASTAN_DCBSKEL_SHARED_H

#include <stdbool.h>
#include <stdint.h>
#include "rastan_dcbskel_runtime.h"

typedef struct RastanDcbskelWork
{
    int16_t anchorX;
    int16_t anchorY;
    uint16_t face;
    int16_t raw50;
    int16_t raw52;
    int16_t raw54;
    int16_t raw56;
} RastanDcbskelWork;

typedef struct RastanSkeletonRenderPlan
{
    uint16_t shape[3];
    uint16_t count;
} RastanSkeletonRenderPlan;

typedef enum RastanSkeletonPostHitDecision
{
    RAST_SKEL_POST_HIT_CONTINUE_ATTACK = 0,
    RAST_SKEL_POST_HIT_ENTER_SINK
} RastanSkeletonPostHitDecision;

enum
{
    RAST_SKEL_RENDER_HELPER_ADDR = 0xFD53,
    RAST_SKEL_RENDER_TABLE_A_ADDR = 0xFD9C,
    RAST_SKEL_RENDER_TABLE_B_ADDR = 0xFDA6,
    RAST_SKEL_MAIN_SHAPE_WORD_ADDR = 0xFDB0,
    RAST_SKEL_SELECTOR_TABLE_ADDR = 0xFDB2,
    RAST_SKEL_BODY_WORK_ADDR = 0xFE9C,
    RAST_SKEL_CLEARANCE_WORK_ADDR = 0xFF84,
    RAST_SKEL_POST_HIT_ADDR = 0xFFAB
};

RastanDcbskelWork Rastan_SkeletonBuildBodyWorkFE9C(
    const RastanDcbView *skel);

RastanDcbskelWork Rastan_SkeletonBuildClearanceWorkFF84(
    const RastanDcbView *skel);

RastanSkeletonRenderPlan Rastan_SkeletonBuildRenderPlanFD53(
    uint16_t mainShape,
    uint16_t face,
    uint16_t selectorByteOffset);

uint16_t Rastan_SkeletonSelectorForAttackFrame(uint16_t frame);

RastanSkeletonPostHitDecision Rastan_SkeletonPostHitFFAB(
    RastanDcbView *skel,
    uint16_t rngWord,
    uint16_t rawDp06);

#endif
