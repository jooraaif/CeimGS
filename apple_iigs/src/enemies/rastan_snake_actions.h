/*
 CeimGS - Serpent action definitions

 Shared native action identifiers for the Serpent Lady.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SNAKE_ACTIONS_H
#define RASTAN_SNAKE_ACTIONS_H

/* DCBSKEL Snake ACTION1 values. Shared by the historical tables and the
 * production runtime: one declaration, with both existing typedef names. */
typedef enum RastanSnakeAction
{
    RAST_SNAKE_COMBAT_DRAW      = 0x00,
    RAST_SNAKE_GROUND_MOVE      = 0x02,
    RAST_SNAKE_LEAP_RISE        = 0x04,
    RAST_SNAKE_LEAP_FALL        = 0x06,
    RAST_SNAKE_LEDGE_FALL_START = 0x08,
    RAST_SNAKE_LEDGE_FALL       = 0x0A,
    RAST_SNAKE_STEP_UP          = 0x0C,
    RAST_SNAKE_STEP_SETTLE      = 0x0E,
    RAST_SNAKE_ATTACK_CONTINUE  = 0x10
} RastanSnakeAction;
typedef RastanSnakeAction RastanSnakeAction1;

#endif
