/*
 CeimGS - Resident ground warrior behavior interface

 Types and declarations for resident ground warrior behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RESIDENT_GROUND_WARRIORS_H
#define RASTAN_RESIDENT_GROUND_WARRIORS_H

#include <stdint.h>

enum
{
    RAST_GREEN_WARRIOR_TYPE = 0x02,
    RAST_GREEN_WARRIOR_INIT_FIELD_2BB1 = 48,
    RAST_GREEN_WARRIOR_SCORE_UNITS = 3,

    RAST_SWORD_WARRIOR_TYPE = 0x1E,
    RAST_SWORD_WARRIOR_INIT_FIELD_2BB1 = 48,
    RAST_SWORD_WARRIOR_SCORE_UNITS = 1
};

typedef enum RastanGroundWarriorAction
{
    RAST_GROUND_WARRIOR_COMBAT_OR_DRAW = 0x00,
    RAST_GROUND_WARRIOR_GROUND_MOVE    = 0x02,
    RAST_GROUND_WARRIOR_LEAP_RISE      = 0x04,
    RAST_GROUND_WARRIOR_LEAP_FALL      = 0x06,
    RAST_GROUND_WARRIOR_FALL_START     = 0x08,
    RAST_GROUND_WARRIOR_FALL_CONTINUE  = 0x0A,
    RAST_GROUND_WARRIOR_STEP_UP         = 0x0C,
    RAST_GROUND_WARRIOR_STEP_SETTLE     = 0x0E,
    RAST_SWORD_WARRIOR_COMBAT_MACHINE  = 0x10
} RastanGroundWarriorAction;

/*
 * Direct RASTAN1 correction:
 * table $03:A697 maps $02->$A7A8 (standing) and $04->$A765 (jumping).
 */
typedef enum RastanSwordWarriorAction2
{
    RAST_SWORD_WARRIOR_COMBAT_DECIDE    = 0x00,
    RAST_SWORD_WARRIOR_ATTACK_STANDING  = 0x02,
    RAST_SWORD_WARRIOR_ATTACK_JUMPING   = 0x04,
    RAST_SWORD_WARRIOR_ATTACK_LOW       = 0x06
} RastanSwordWarriorAction2;

extern const uint16_t g_rastanGreenWarriorActionHandlers[8];
extern const uint16_t g_rastanSwordWarriorActionHandlers[9];
extern const uint16_t g_rastanSwordWarriorAction2Handlers[4];

extern const uint16_t g_rastanGreenWarriorAttackShapes[10];
extern const uint16_t g_rastanSwordWarriorAttackShapes[10];
extern const int16_t g_rastanSwordWarriorJumpAttackYDelta[9];

#endif
