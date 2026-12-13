/*
 CeimGS - Dragon boss behavior interface

 Types and declarations for dragon boss behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DRAGON_H
#define RASTAN_DRAGON_H

enum
{
    RAST_DCB_DRAGON_MASTER = 0x7A,
    RAST_DCB_DRAGON_FIRE   = 0x7C,
    RAST_DCB_DRAGON_DEATH  = 0x7E,

    RAST_DRAGON_INITIAL_HEALTH = 100,
    RAST_DRAGON_FIRE_FAMILIES  = 6,
    RAST_DRAGON_FIRE_FRAMES    = 9
};

typedef enum RastanDragonState
{
    RAST_DRAGON_TRACK_IDLE   = 0x00,
    RAST_DRAGON_START_FIRE   = 0x02,
    RAST_DRAGON_FIRE_ACTIVE  = 0x04,
    RAST_DRAGON_FIRE_HOLD    = 0x06,
    RAST_DRAGON_RETURN_IDLE  = 0x08,
    RAST_DRAGON_DEATH        = 0x0A
} RastanDragonState;

#endif
