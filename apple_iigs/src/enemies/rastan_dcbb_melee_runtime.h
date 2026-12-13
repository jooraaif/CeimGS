/*
 CeimGS - Climbing warrior melee runtime interface

 Types and declarations for climbing warrior melee runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBB_MELEE_RUNTIME_H
#define RASTAN_DCBB_MELEE_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_dcbb_melee_climber.h"

typedef struct RastanDcbbMeleeWork
{
    int16_t baseX;
    int16_t baseY;
    int16_t left;
    int16_t right;
    int16_t top;
    int16_t bottom;
    uint16_t secondaryDamage;
    uint16_t contactDamage;
} RastanDcbbMeleeWork;

typedef struct RastanDcbbClearanceWork
{
    int16_t anchorX;
    int16_t anchorY;
    uint16_t face;
    int16_t raw50;
    int16_t raw52;
    int16_t raw54;
    int16_t raw56;
} RastanDcbbClearanceWork;

typedef enum RastanDcbbAttackChoice
{
    RAST_DCBB_ATTACK_NONE = 0,
    RAST_DCBB_ATTACK_STANDING,
    RAST_DCBB_ATTACK_JUMPING,
    RAST_DCBB_ATTACK_LOW
} RastanDcbbAttackChoice;

typedef enum RastanDcbbAttackStep
{
    RAST_DCBB_ATTACK_STEP_ACTIVE = 0,
    RAST_DCBB_ATTACK_STEP_COMPLETE
} RastanDcbbAttackStep;

enum
{
    RAST_DCBB_COMBAT_CHOOSER_ADDR = 0xF846,
    RAST_DCBB_ATTACK_JUMP_ADDR = 0xF5D0,
    RAST_DCBB_ATTACK_STAND_ADDR = 0xF634,
    RAST_DCBB_ATTACK_LOW_ADDR = 0xF70A,
    RAST_DCBB_DAMAGE_TABLE_ADDR = 0xF840,
    RAST_DCBB_CLEARANCE_WORK_ADDR = 0xFC32,
    RAST_DCBB_COLLISION_WORK_ADDR = 0xFC9E,
    RAST_DCBB_WEAPON_COMPOSITOR_ADDR = 0xFB2B
};

/* Idle chooser admission owns the original DEC/BMI and proximity gates.
 * The following selector is passed an already-consumed RNG word. */
bool Rastan_DcbbAttackReady(RastanDcbView *fighter,
                                 int16_t playerX, int16_t playerY);
RastanDcbbAttackChoice Rastan_DcbbChooseAttack(
    RastanDcbView *fighter,
    int16_t playerX,
    int16_t playerY,
    uint16_t rngWord,
    bool jumpClearanceExact);

RastanDcbbClearanceWork Rastan_DcbbBuildClearanceWorkFC32(
    const RastanDcbView *fighter);

RastanDcbbMeleeWork Rastan_DcbbBuildMeleeWorkFC9E(
    const RastanDcbView *fighter);

RastanDcbbAttackStep Rastan_DcbbAdvanceStandingAttack(
    RastanDcbView *fighter);

RastanDcbbAttackStep Rastan_DcbbAdvanceJumpAttack(
    RastanDcbView *fighter);

RastanDcbbAttackStep Rastan_DcbbAdvanceLowAttack(
    RastanDcbView *fighter);

uint16_t Rastan_DcbbCurrentBodyShape(const RastanDcbView *fighter);

#endif
