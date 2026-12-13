/*
 CeimGS - Swinging rope runtime interface

 Types and declarations for swinging rope runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SWINGING_ROPE_RUNTIME_H
#define RASTAN_SWINGING_ROPE_RUNTIME_H

#include <stdint.h>

enum
{
    RAST_ROPE_PLAYER_ACTION_SWINGING = 0x001C,
    RAST_ROPE_DETACH_STAMP_BIT        = 0x8000,
    RAST_ROPE_REGRAB_LOCKOUT_UPDATES  = 0x0014
};

typedef struct RastanRopePlayerControl
{
    uint16_t action1;
    uint16_t action2;
    uint16_t step1;
} RastanRopePlayerControl;

/* Exact retail attachable Action1 set: $08,$0A,$0C,$0E,$10. */
int Rastan_RopePlayerActionCanAttach(uint16_t action1);

/* Exact player-state writes performed on a successful rope attachment. */
void Rastan_RopeEnterPlayerSwingState(RastanRopePlayerControl *player);

/* Raw retail detach-stamp/lockout arithmetic. */
uint16_t Rastan_RopeMakeDetachStamp(uint16_t currentFrame);
uint16_t Rastan_RopeDetachAge(uint16_t currentFrame,
                                   uint16_t savedDetachStamp);
int Rastan_RopeRegrabLockoutExpired(uint16_t currentFrame,
                                         uint16_t savedDetachStamp);

#endif
