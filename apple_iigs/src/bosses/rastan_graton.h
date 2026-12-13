/*
 CeimGS - Graton boss behavior interface

 Types and declarations for graton boss behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_GRATON_H
#define RASTAN_GRATON_H

#include <stdint.h>

typedef enum RastanGratonAction1
{
    GRATON_ATTACK_STAND = 0x00,
    GRATON_PURSUE       = 0x02,
    GRATON_HOP_UP       = 0x04,
    GRATON_HOP_DOWN     = 0x06,
    GRATON_FALL         = 0x08,
    GRATON_LEAP_UP      = 0x0A,
    GRATON_INTRO        = 0x0C
} RastanGratonAction1;

typedef enum RastanGratonAction2
{
    GRATON_ATTACK_SELECT       = 0x00,
    GRATON_HALBERD_THRUST      = 0x02,
    GRATON_HALBERD_RAISE_CYCLE = 0x04,
    GRATON_ATTACK_UNUSED_06    = 0x06
} RastanGratonAction2;

enum
{
    GRATON_DCB_TYPE      = 0x54,
    GRATON_DRAW_PRIORITY = 2,
    /* compatibility alias; Pass48 proves $2B39 is draw priority */
    GRATON_SHAPE_SET     = GRATON_DRAW_PRIORITY,
    GRATON_INITIAL_LIFE  = 30,
    GRATON_INITIAL_SPEED = 2,

    GRATON_KNIFE_COUNT   = 5,
    GRATON_KNIFE_PERIOD  = 100,
    GRATON_KNIFE_FALL_DY = 6
};

extern const int16_t g_gratonHopUpY[4];
extern const int16_t g_gratonHopDownY[4];
extern const int16_t g_gratonLeapUpY[8];

#endif
