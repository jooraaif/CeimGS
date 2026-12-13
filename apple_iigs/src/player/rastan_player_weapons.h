/*
 CeimGS - Player weapons interface

 Types and declarations for player weapons.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_WEAPONS_H
#define RASTAN_PLAYER_WEAPONS_H

#include <stdint.h>

enum { RAST_WEAPON_ATTACK_FRAME_COUNT = 8u };

typedef enum RastanPlayerWeapon
{
    RAST_PLAYER_WEAPON_SWORD = 0,
    RAST_PLAYER_WEAPON_BATTLE_AXE = 1,
    RAST_PLAYER_WEAPON_MACE = 2,
    RAST_PLAYER_WEAPON_FIRE_SWORD = 3
} RastanPlayerWeapon;

typedef struct RastanAttackRectStep
{
    int16_t x0;
    int16_t x1;
    int16_t y0;
    int16_t y1;
} RastanAttackRectStep;

extern const uint16_t g_rastanPlayerWeaponDamage[4];
extern const uint16_t g_rastanPlayerWeaponAttackShapes[4][RAST_WEAPON_ATTACK_FRAME_COUNT];
extern const RastanAttackRectStep g_rastanPlayerAttackRectFacingA[4][RAST_WEAPON_ATTACK_FRAME_COUNT];
extern const RastanAttackRectStep g_rastanPlayerAttackRectFacingB[4][RAST_WEAPON_ATTACK_FRAME_COUNT];

uint16_t Rastan_SpecialWeaponDuration(uint32_t score);

#endif
