/*
 CeimGS - Chimera and Kemmler behavior interface

 Types and declarations for chimera and kemmler behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CHIMERA_KEMMLER_H
#define RASTAN_CHIMERA_KEMMLER_H
#include <stdint.h>
enum
{
    RAST_CHIMERA_TYPE = 0x26,
    RAST_CHIMERA_FIREBALL_TYPE = 0x28,
    RAST_CHIMERA_INIT_FIELD_2BB1 = 0x30,
    RAST_CHIMERA_FIREBALL_INIT_FIELD_2BB1 = 0x30,
    RAST_CHIMERA_INITIAL_ACTION = 0x02,
    RAST_CHIMERA_ATTACK_TICKS = 18,
    RAST_CHIMERA_FIRE_STEP = 6
};
typedef enum RastanChimeraAction
{
    RAST_CHIMERA_FIREBALL_ATTACK = 0x00,
    RAST_CHIMERA_GROUND_MOVE = 0x02,
    RAST_CHIMERA_LEAP_RISE = 0x04,
    RAST_CHIMERA_LEAP_FALL = 0x06,
    RAST_CHIMERA_LEDGE_FALL_START = 0x08,
    RAST_CHIMERA_LEDGE_FALL_CONTINUE = 0x0A,
    RAST_CHIMERA_STEP_UP = 0x0C,
    RAST_CHIMERA_STEP_SETTLE = 0x0E
} RastanChimeraAction;
typedef enum RastanChimeraGroundQueryResult
{
    RAST_CHIMERA_GROUND_REVERSE = 0,
    RAST_CHIMERA_GROUND_ADVANCE = 1,
    RAST_CHIMERA_GROUND_STEP_UP = 2,
    RAST_CHIMERA_GROUND_LEDGE_DROP = 3,
    RAST_CHIMERA_GROUND_LEAP = 4
} RastanChimeraGroundQueryResult;
/* Compatibility name retained for the old first-pass source. */
#define RAST_CHIMERA_GROUND_ORIENT_ONLY RAST_CHIMERA_GROUND_REVERSE
typedef struct RastanChimeraFireballSpawn
{
    int16_t xOffset;
    int16_t yOffset;
    uint16_t childAction1;
} RastanChimeraFireballSpawn;
extern const uint16_t g_rastanChimeraActionHandlers[8];
extern const uint16_t g_rastanChimeraAttackShapes[18];
extern const int16_t g_rastanChimeraLeapRiseY[5];
extern const int16_t g_rastanChimeraLeapFallY[6];
extern const int16_t g_rastanChimeraFallStartY[4];
RastanChimeraFireballSpawn Rastan_ChimeraFireballSpawn(
    int facingNegative, int highLane);
#endif
