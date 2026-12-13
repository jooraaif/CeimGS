/*
 CeimGS - Climbing warrior behavior interface

 Types and declarations for climbing warrior behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBB_MELEE_CLIMBER_H
#define RASTAN_DCBB_MELEE_CLIMBER_H

#include <stdint.h>

enum
{
    RAST_DCBB_MELEE_CLIMBER_TYPE = 0x2A,
    RAST_DCBB_MELEE_CLIMBER_LIFE = 6,
    RAST_DCBB_MELEE_CLIMBER_SCORE_UNITS = 4
};

typedef enum RastanDcbbMeleeClimberAction
{
    RAST_DCBB_FIGHTER_COMBAT_DRAW       = 0x00,
    RAST_DCBB_FIGHTER_GROUND_MOVE       = 0x02,
    RAST_DCBB_FIGHTER_LEAP_RISE         = 0x04,
    RAST_DCBB_FIGHTER_LEAP_FALL         = 0x06,
    RAST_DCBB_FIGHTER_LEDGE_FALL_START  = 0x08,
    RAST_DCBB_FIGHTER_LEDGE_FALL        = 0x0A,
    RAST_DCBB_FIGHTER_STEP_UP           = 0x0C,
    RAST_DCBB_FIGHTER_STEP_SETTLE       = 0x0E,
    RAST_DCBB_FIGHTER_COMBAT_DRAW_ALIAS = 0x10,
    RAST_DCBB_FIGHTER_ROPE_ATTACH       = 0x12,
    RAST_DCBB_FIGHTER_ROPE_CLIMB_UP     = 0x14,
    RAST_DCBB_FIGHTER_ROPE_CLIMB_DOWN   = 0x16
} RastanDcbbMeleeClimberAction;

typedef enum RastanDcbbMeleeClimberAction2
{
    RAST_DCBB_FIGHTER_COMBAT_DECIDE   = 0x00,
    RAST_DCBB_FIGHTER_ATTACK_STANDING = 0x02,
    RAST_DCBB_FIGHTER_ATTACK_JUMPING  = 0x04,
    RAST_DCBB_FIGHTER_ATTACK_LOW      = 0x06
} RastanDcbbMeleeClimberAction2;

typedef struct RastanDcbbCollisionBox
{
    int16_t left;
    int16_t right;
    int16_t top;
    int16_t bottom;
} RastanDcbbCollisionBox;

extern const uint16_t g_rastanDcbbMeleeClimberActionHandlers[12];
extern const uint16_t g_rastanDcbbMeleeClimberAction2Handlers[4];
extern const uint16_t g_rastanDcbbRopeUpShapes[7];
extern const uint16_t g_rastanDcbbRopeDownShapes[7];
extern const uint16_t g_rastanDcbbStandingAttackShapes[9];
extern const int16_t g_rastanDcbbJumpAttackYDelta[9];
extern const uint16_t g_rastanDcbbLowAttackShapes[9];
extern const RastanDcbbCollisionBox g_rastanDcbbMeleeCollisionBox;

/* XTRA2: sword 0 -> 8, axe 2 -> 12, mace 4 -> 8 base damage. */
uint16_t Rastan_DcbbMeleeDamage(uint16_t xtra2);

#endif
