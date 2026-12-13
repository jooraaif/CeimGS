/*
 CeimGS - Resident ground warrior runtime interface

 Types and declarations for resident ground warrior runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RESIDENT_GROUND_WARRIORS_RUNTIME_H
#define RASTAN_RESIDENT_GROUND_WARRIORS_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_resident_ground_warriors.h"

typedef enum RastanGroundProbeResult
{
    RAST_GW_PROBE_REVERSE = 0,
    RAST_GW_PROBE_ADVANCE = 1,
    RAST_GW_PROBE_STEP_UP = 2,
    RAST_GW_PROBE_FALL_START = 3,
    RAST_GW_PROBE_LEAP_RISE = 4
} RastanGroundProbeResult;

typedef enum RastanSwordAttackChoice
{
    RAST_SWORD_CHOICE_NONE = 0,
    RAST_SWORD_CHOICE_STANDING,
    RAST_SWORD_CHOICE_JUMPING,
    RAST_SWORD_CHOICE_LOW
} RastanSwordAttackChoice;

typedef enum RastanResidentHitOutcome
{
    RAST_RESIDENT_HIT_NONE = 0,
    RAST_RESIDENT_HIT_KILLED
} RastanResidentHitOutcome;

RastanDcbIndex Rastan_GreenWarriorConstruct(
    int16_t spawnX, int16_t incomingY, int16_t playerX);

RastanDcbIndex Rastan_SwordWarriorConstruct(
    int16_t spawnX, int16_t incomingY, int16_t playerX);

void Rastan_GroundWarriorApplyProbe(
    RastanDcbView *actor,
    RastanGroundProbeResult result,
    uint16_t probeY);

void Rastan_GroundWarriorAdvanceLeapRise(RastanDcbView *actor);
void Rastan_GroundWarriorAdvanceLeapFall(RastanDcbView *actor);
void Rastan_GroundWarriorAdvanceFallStart(RastanDcbView *actor);

void Rastan_GroundWarriorApplyFallGround(
    RastanDcbView *actor,
    bool groundCarrySet,
    int16_t rawDp0E,
    int16_t landingYOffset);

void Rastan_GroundWarriorAdvanceStepUp(RastanDcbView *actor);
void Rastan_GroundWarriorAdvanceStepSettle(RastanDcbView *actor);

/* $A080/$A69F signed modular attack envelope, before attack-selection RNG. */
bool Rastan_GroundWarriorAttackInRange(
    const RastanDcbView *actor, int16_t playerX, int16_t playerY);

/* Native attack-state entry, shared by original admission and optional host policy. */
void Rastan_GreenWarriorBeginAttack(RastanDcbView *actor);

bool Rastan_GreenWarriorTryBeginAttack(
    RastanDcbView *actor,
    int16_t playerX,
    int16_t playerY);

bool Rastan_GreenWarriorAdvanceAttack(RastanDcbView *actor);

RastanSwordAttackChoice Rastan_SwordWarriorChooseAttack(
    RastanDcbView *actor,
    int16_t playerX,
    int16_t playerY,
    uint16_t rngWord);

void Rastan_SwordWarriorBeginAttack(
    RastanDcbView *actor,
    RastanSwordAttackChoice choice);

bool Rastan_SwordWarriorAdvanceAttack(RastanDcbView *actor);

RastanResidentHitOutcome Rastan_ResidentOneHitClassify(
    uint16_t collisionReturn);

uint16_t Rastan_GreenWarriorKillScoreUnits(void);
uint16_t Rastan_SwordWarriorKillScoreUnits(void);

#endif
