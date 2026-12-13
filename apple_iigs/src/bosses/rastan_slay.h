/*
 CeimGS - Slay boss behavior interface

 Types and declarations for slay boss behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SLAY_H
#define RASTAN_SLAY_H
#include <stdint.h>
typedef enum RastanSlayAction1
{
 SLAY_GROUND_ATTACK_BASE = 0x00, SLAY_PURSUE = 0x02, SLAY_FLIGHT_ASCEND_6 = 0x04,
 SLAY_FLIGHT_DESCEND_6 = 0x06, SLAY_FALL_LAND = 0x08, SLAY_LEAP_ASCEND_8 = 0x0A,
 SLAY_INTRO = 0x0C, SLAY_AIR_ATTACK_BASE = 0x0E, SLAY_TAKEOFF_ANIM = 0x10,
 SLAY_CLIMB_TO_HOVER = 0x12, SLAY_HOVER = 0x14, SLAY_SWOOP = 0x16
} RastanSlayAction1;
enum {SLAY_DCB_TYPE = 0x58, SLAY_SHAPE_SET = 2, SLAY_INITIAL_LIFE = 30,
SLAY_INITIAL_SPEED = -2, SLAY_ORB_CHANNELS = 4, SLAY_ORBS_PER_CHANNEL = 3};
extern const int16_t g_slayAscend6Y[6];
extern const int16_t g_slayDescend6Y[6];
extern const int16_t g_slayLeap8Y[8];
#endif
