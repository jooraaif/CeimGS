/*
 CeimGS - Mantis behavior interface

 Types and declarations for mantis behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_MANY_ARMED_BUG_H
#define RASTAN_MANY_ARMED_BUG_H

#include <stdint.h>

enum
{
    RAST_MANY_ARMED_BUG_TYPE = 0x20,
    RAST_MANY_ARMED_BUG_INIT_FIELD_2BB1 = 48,
    RAST_MANY_ARMED_BUG_SCORE_UNITS = 2,

    RAST_MANY_ARMED_BUG_PROJECTILE_TYPE = 0x22,
    RAST_MANY_ARMED_BUG_PROJECTILE_LIFE = 12
};

extern const uint16_t g_rastanManyArmedBugActionHandlers[8];
extern const uint16_t g_rastanBugProjectileActionHandlers[2];
extern const uint16_t g_rastanBugProjectileLeftShapes[8];
extern const uint16_t g_rastanBugProjectileRightShapes[8];

#endif
