/*
 CeimGS - Mantis runtime interface

 Types and declarations for mantis runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_MANY_ARMED_BUG_RUNTIME_H
#define RASTAN_MANY_ARMED_BUG_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_many_armed_bug.h"

typedef enum RastanBugAttackEvent
{
    RAST_BUG_ATTACK_CONTINUE = 0,
    RAST_BUG_ATTACK_SPAWN_PROJECTILE,
    RAST_BUG_ATTACK_FINISHED
} RastanBugAttackEvent;

typedef struct RastanBugProjectileSpawn
{
    int16_t x;
    int16_t y;
    uint16_t action1;
    uint16_t initField2BB1;
} RastanBugProjectileSpawn;

/* $B059 encounter entry: spawnY is the unadjusted FLG row coordinate. */
RastanDcbIndex Rastan_ManyArmedBugConstruct(
    int16_t spawnX,
    int16_t spawnY,
    int16_t playerX);

void Rastan_ManyArmedBugApplyGroundProbe(
    RastanDcbView *bug,
    uint16_t probeResult,
    uint16_t probeY);

void Rastan_ManyArmedBugAdvanceLeapRise(RastanDcbView *bug);
void Rastan_ManyArmedBugAdvanceLeapFall(RastanDcbView *bug);
void Rastan_ManyArmedBugAdvanceFallStart(RastanDcbView *bug);

void Rastan_ManyArmedBugApplyFallGround(
    RastanDcbView *bug,
    bool groundCarrySet,
    int16_t rawDp0E);

void Rastan_ManyArmedBugAdvanceStepUp(RastanDcbView *bug);
void Rastan_ManyArmedBugAdvanceStepSettle(RastanDcbView *bug);

/* Native attack entry shared by the retail and optional admission policies. */
void Rastan_ManyArmedBugBeginAttack(RastanDcbView *bug, int16_t playerX);

bool Rastan_ManyArmedBugTryBeginAttack(
    RastanDcbView *bug,
    int16_t playerX,
    int16_t playerY,
    uint16_t rngWord);

RastanBugAttackEvent Rastan_ManyArmedBugAdvanceAttack(
    RastanDcbView *bug,
    uint16_t rngWord);

RastanBugProjectileSpawn Rastan_ManyArmedBugProjectileSpawn(
    const RastanDcbView *bug);

RastanDcbIndex Rastan_BugProjectileConstruct(
    const RastanBugProjectileSpawn *spawn);

uint16_t Rastan_BugProjectileAdvance(RastanDcbView *projectile);

bool Rastan_ManyArmedBugAcceptedHitKills(uint16_t collisionReturn);
uint16_t Rastan_ManyArmedBugKillScoreUnits(void);

#endif
