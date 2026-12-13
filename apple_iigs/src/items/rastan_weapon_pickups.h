/*
 CeimGS - Weapon pickup definitions interface

 Types and declarations for weapon pickup definitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_WEAPON_PICKUPS_H
#define RASTAN_WEAPON_PICKUPS_H

#include <stdint.h>

enum
{
    RAST_BATTLE_AXE_PICKUP_TYPE = 0x0C,
    RAST_FIRE_SWORD_PICKUP_TYPE = 0x0E,
    RAST_MACE_PICKUP_TYPE        = 0x16
};

typedef enum RastanWeaponSelector
{
    RAST_WEAPON_DEFAULT    = 0,
    RAST_WEAPON_BATTLE_AXE = 1,
    RAST_WEAPON_MACE       = 2,
    RAST_WEAPON_FIRE_SWORD = 3
} RastanWeaponSelector;

enum
{
    RAST_BATTLE_AXE_PICKUP_SCORE = 2,
    RAST_MACE_PICKUP_SCORE       = 3,
    RAST_FIRE_SWORD_PICKUP_SCORE = 4,
    /* $45F9 is a packed persistent object/stage-state byte, not weapon runtime. */
    RAST_FIRE_SWORD_PACKED_STATE_INIT = 0x00FF,
    RAST_FIRE_SWORD_AUX_STATE_INIT = RAST_FIRE_SWORD_PACKED_STATE_INIT
};

extern const uint16_t g_rastanBattleAxePickupShapes[4];
extern const uint16_t g_rastanMacePickupShapes[4];
extern const uint16_t g_rastanFireSwordPickupShapes[3];

#endif
