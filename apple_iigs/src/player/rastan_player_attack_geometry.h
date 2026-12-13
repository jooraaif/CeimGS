/*
 CeimGS - Player attack geometry interface

 Types and declarations for player attack geometry.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_ATTACK_GEOMETRY_H
#define RASTAN_PLAYER_ATTACK_GEOMETRY_H

#include <stdint.h>
#include "rastan_player_weapons.h"

typedef struct RastanPlayerAttackGeometryState
{
    uint16_t step2;
    /* Raw $3061 is shared by Action2=$00 idle weapon animation and Action2=$06 downward attack. */
    uint16_t downSubphase3061;
} RastanPlayerAttackGeometryState;

enum RastanPlayerAttackGeometryWriteMask
{
    RAST_PLAYER_GEOM_WRITE_DAMAGE  = 1u << 0,
    RAST_PLAYER_GEOM_WRITE_LEFT    = 1u << 1,
    RAST_PLAYER_GEOM_WRITE_RIGHT   = 1u << 2,
    RAST_PLAYER_GEOM_WRITE_TOP     = 1u << 3,
    RAST_PLAYER_GEOM_WRITE_BOTTOM  = 1u << 4,
    RAST_PLAYER_GEOM_WRITE_SPARK_X = 1u << 5,
    RAST_PLAYER_GEOM_WRITE_SPARK_Y = 1u << 6,
    RAST_PLAYER_GEOM_WRITE_ALL     = 0x7Fu
};

typedef struct RastanPlayerAttackGeometryPlan
{
    RastanPlayerAttackGeometryState state;
    uint16_t damage;
    uint8_t meleeEnabled;
    uint8_t writeMask;
    uint16_t left;
    uint16_t right;
    uint16_t top;
    uint16_t bottom;
    uint16_t sparkX;
    uint16_t sparkY;
    uint16_t shape;
    uint16_t drawX;
    uint16_t drawY;
    uint8_t requestFireSwordProjectile;
    uint16_t projectileMode;
    uint16_t projectileX;
    uint16_t projectileY;
} RastanPlayerAttackGeometryPlan;


/* Action2 $00 path in shipping $02:823A/$8260/$82C5/$8306.
   raw3061 is the shared five-subframe cursor observed on entry (0..4). */
int Rastan_PlayerPlanIdleWeaponGeometry(
    RastanPlayerWeapon weapon,
    uint16_t action1,
    uint16_t raw3061,
    uint8_t faceNegative,
    uint16_t playerX,
    uint16_t playerY,
    RastanPlayerAttackGeometryPlan *out);

/* Action2 $02 path in shipping $02:8252/$8374. STEP2 is the value after torso render. */
int Rastan_PlayerPlanNormalAttackGeometry(
    RastanPlayerWeapon weapon,
    uint16_t action1,
    uint16_t step2,
    uint8_t faceNegative,
    uint16_t playerX,
    uint16_t playerY,
    RastanPlayerAttackGeometryPlan *out);

/* Action2 $04 path in shipping $02:8640. STEP2 is the value after torso render. */
int Rastan_PlayerPlanUpAttackGeometry(
    RastanPlayerWeapon weapon,
    uint16_t action1,
    uint16_t step2,
    uint8_t faceNegative,
    uint16_t playerX,
    uint16_t playerY,
    RastanPlayerAttackGeometryPlan *out);

/* Action2 $06 path in shipping $02:8844. This path itself owns STEP2 progression. */
int Rastan_PlayerPlanDownAttackGeometry(
    RastanPlayerWeapon weapon,
    uint16_t step2,
    uint16_t downSubphase3061,
    uint8_t faceNegative,
    uint16_t playerX,
    uint16_t playerY,
    RastanPlayerAttackGeometryPlan *out);

#endif
