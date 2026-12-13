/*
 CeimGS - Skeleton combat interface

 Types and declarations for skeleton combat.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBSKEL_SKELETON_COMBAT_H
#define RASTAN_DCBSKEL_SKELETON_COMBAT_H

#include <stdbool.h>
#include <stdint.h>
#include "rastan_dcbskel_runtime.h"

typedef struct RastanSkeletonRawAttackRecord
{
    int16_t word[6];
} RastanSkeletonRawAttackRecord;

typedef enum RastanSkeletonChoice
{
    RAST_SKEL_CHOICE_NONE = 0,
    RAST_SKEL_CHOICE_ATTACK_A,
    RAST_SKEL_CHOICE_ATTACK_JUMP,
    RAST_SKEL_CHOICE_ATTACK_LOW,
    RAST_SKEL_CHOICE_SINK
} RastanSkeletonChoice;

typedef enum RastanSkeletonAttackUpdate
{
    RAST_SKEL_ATTACK_NOT_ACTIVE = 0,
    RAST_SKEL_ATTACK_ACTIVE,
    RAST_SKEL_ATTACK_RETURN_TO_GROUND
} RastanSkeletonAttackUpdate;

typedef enum RastanSkeletonHitOutcome
{
    RAST_SKEL_HIT_NONE = 0,
    RAST_SKEL_HIT_SURVIVED,
    RAST_SKEL_HIT_KILLED,
    RAST_SKEL_HIT_OFFSCREEN_CLEANUP
} RastanSkeletonHitOutcome;

enum
{
    RAST_SKEL_COMBAT_CHOOSER_ADDR = 0xFC66,
    RAST_SKEL_ATTACK_A_ADDR = 0xFB2B,
    RAST_SKEL_ATTACK_JUMP_ADDR = 0xFAD6,
    RAST_SKEL_ATTACK_LOW_ADDR = 0xFBC2,
    RAST_SKEL_ATTACK_RECORDS_ADDR = 0xFDC4,
    RAST_SKEL_BODY_HIT_ADDR = 0xFECF,
    RAST_SKEL_CLEARANCE_WORK_ADDR = 0xFF84,
    RAST_SKEL_POST_HIT_HELPER_ADDR = 0xFFAB
};

RastanSkeletonChoice Rastan_SkeletonChooseCombat(
    RastanDcbView *skel,
    int16_t playerX,
    int16_t playerY,
    uint16_t rngSelect,
    bool jumpClearanceExact,
    uint16_t rngSink);

uint16_t Rastan_SkeletonAttackMainShape(const RastanDcbView *skel);

const RastanSkeletonRawAttackRecord *Rastan_SkeletonAttackRecord(
    const RastanDcbView *skel);

RastanSkeletonAttackUpdate Rastan_SkeletonAdvanceAttack(
    RastanDcbView *skel);

void Rastan_SkeletonAdvanceAttackFrame(RastanDcbView *skel);

RastanSkeletonHitOutcome Rastan_SkeletonApplyAcceptedDamage(
    RastanDcbView *skel, uint16_t collisionReturn);

uint16_t Rastan_SkeletonAttackKillScoreUnits(uint16_t action2);

RastanSkeletonHitOutcome Rastan_SkeletonClassifyBodyHit(
    RastanDcbView *skel,
    int16_t playerX,
    int16_t playerY,
    uint16_t collisionReturn,
    bool survivingHitRandomBitSet);

uint16_t Rastan_SkeletonBodyKillScoreUnits(void);

#endif
