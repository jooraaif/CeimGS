/*
 CeimGS - DCBSKEL enemy interface

 Native enemy types, action definitions and shared data declarations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBSKEL_ENEMIES_H
#define RASTAN_DCBSKEL_ENEMIES_H

#include <stdint.h>
#include "rastan_snake_actions.h"

enum
{
    RAST_DCBSKEL_SNAKE_TYPE = 0x40,
    RAST_DCBSKEL_SNAKE_INIT_FIELD_2BB1 = 48,
    RAST_DCBSKEL_SNAKE_DAMAGE = 8,

    RAST_DCBSKEL_GOAT_MAN_TYPE = 0x4C,
    RAST_DCBSKEL_GOAT_MAN_LIFE = 6,
    RAST_DCBSKEL_GOAT_MAN_SCORE_UNITS = 4,
    RAST_DCBSKEL_GOAT_MAN_DAMAGE = 8,

    RAST_DCBSKEL_SKELETON_TYPE = 0x62,
    RAST_DCBSKEL_SKELETON_LIFE = 9,
    RAST_DCBSKEL_SKELETON_DAMAGE = 8
};

typedef enum RastanGoatManAction
{
    RAST_GOAT_COMBAT_DRAW      = 0x00,
    RAST_GOAT_GROUND_MOVE      = 0x02,
    RAST_GOAT_LEAP_RISE        = 0x04,
    RAST_GOAT_LEAP_FALL        = 0x06,
    RAST_GOAT_LEDGE_FALL_START = 0x08,
    RAST_GOAT_LEDGE_FALL       = 0x0A,
    RAST_GOAT_STEP_UP          = 0x0C,
    RAST_GOAT_STEP_SETTLE      = 0x0E
} RastanGoatManAction;

typedef enum RastanSkeletonAction
{
    RAST_SKEL_COMBAT_DRAW        = 0x00,
    RAST_SKEL_GROUND_MOVE        = 0x02,
    RAST_SKEL_LEAP_RISE          = 0x04,
    RAST_SKEL_LEAP_FALL          = 0x06,
    RAST_SKEL_LEDGE_FALL_START   = 0x08,
    RAST_SKEL_LEDGE_FALL         = 0x0A,
    RAST_SKEL_STEP_UP            = 0x0C,
    RAST_SKEL_STEP_SETTLE        = 0x0E,
    RAST_SKEL_COMBAT_DRAW_ALIAS  = 0x10,
    RAST_SKEL_GROUND_SINK        = 0x12
} RastanSkeletonAction;

typedef enum RastanSkeletonAction2
{
    RAST_SKEL_COMBAT_DECIDE = 0x00,
    RAST_SKEL_ATTACK_A      = 0x02,
    RAST_SKEL_ATTACK_JUMP   = 0x04,
    RAST_SKEL_ATTACK_LOW    = 0x06
} RastanSkeletonAction2;

extern const uint16_t g_rastanSnakeActionHandlers[9];
extern const uint16_t g_rastanSnakeWalkShapes[8];
extern const uint16_t g_rastanSnakeAttackShapes[8];
extern const int16_t g_rastanSnakeLeapRiseY[4];
extern const int16_t g_rastanSnakeLeapFallY[4];

extern const uint16_t g_rastanGoatActionHandlers[8];
extern const uint16_t g_rastanGoatWalkShapes[8];
extern const uint16_t g_rastanGoatAttackShapes[10];
extern const int16_t g_rastanGoatLeapRiseY[4];
extern const int16_t g_rastanGoatLeapFallY[4];

extern const uint16_t g_rastanSkeletonActionHandlers[10];
extern const uint16_t g_rastanSkeletonAction2Handlers[4];
extern const uint16_t g_rastanSkeletonWalkShapes[8];
extern const int16_t g_rastanSkeletonJumpAttackY[9];
extern const uint16_t g_rastanSkeletonSinkSlices[12];

#endif
