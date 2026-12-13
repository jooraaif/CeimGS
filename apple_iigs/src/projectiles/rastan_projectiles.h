/*
 CeimGS - Projectile definitions interface

 Types and declarations for projectile definitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PROJECTILES_H
#define RASTAN_PROJECTILES_H

#include "../dcb/rastan_dcb_runtime.h"

enum
{
    RAST_DCB_FIRE_SWORD_PROJECTILE     = 0x10,
    RAST_DCB_MANY_ARMED_PROJECTILE     = 0x22,

    /* resident type $26 constructs this at $03:AC47 */
    RAST_DCB_CHIMERA_FIREBALL          = 0x28,

    /* dead/unconstructed dispatch alias of $28 */
    RAST_DCB_CHIMERA_FIREBALL_ALIAS    = 0x2E,

    /* DCBB Medusa child projectile */
    RAST_DCB_MEDUSA_GAS                = 0x3E,

    RAST_DCB_FIRE_PROJECTILE           = 0x68
};

typedef enum RastanFireSwordDirection
{
    RAST_FIRE_SWORD_LEFT  = 0x00,
    RAST_FIRE_SWORD_RIGHT = 0x02,
    RAST_FIRE_SWORD_UP    = 0x04,
    RAST_FIRE_SWORD_DOWN  = 0x06
} RastanFireSwordDirection;

enum
{
    RAST_FIRE_SWORD_LIFETIME_TICKS = 20
};

extern const uint16_t g_rastanFireSwordShapes[4];

typedef enum RastanChimeraFireballAction
{
    RAST_FIREBALL_LEFT_LOW   = 0x00,
    RAST_FIREBALL_RIGHT_LOW  = 0x02,
    RAST_FIREBALL_LEFT_HIGH  = 0x04,
    RAST_FIREBALL_RIGHT_HIGH = 0x06,
    RAST_FIREBALL_DROP       = 0x08
} RastanChimeraFireballAction;

#define RAST_FIREBALL_ARC_TICKS 20u

extern const int16_t g_rastanFireballYDelta[RAST_FIREBALL_ARC_TICKS];
extern const int16_t g_rastanFireballXLeftLow[RAST_FIREBALL_ARC_TICKS];
extern const int16_t g_rastanFireballXRightLow[RAST_FIREBALL_ARC_TICKS];
extern const int16_t g_rastanFireballXLeftHigh[RAST_FIREBALL_ARC_TICKS];
extern const int16_t g_rastanFireballXRightHigh[RAST_FIREBALL_ARC_TICKS];
extern const uint16_t g_rastanFireballArcShapes[RAST_FIREBALL_ARC_TICKS];

#endif
