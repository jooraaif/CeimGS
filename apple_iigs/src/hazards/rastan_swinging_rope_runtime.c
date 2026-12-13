/*
 CeimGS - Swinging rope runtime

 Reconstruct rope motion and interaction state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_swinging_rope_runtime.h"

int Rastan_RopePlayerActionCanAttach(uint16_t action1)
{
    switch (action1)
    {
    case 0x0008u:
    case 0x000Au:
    case 0x000Cu:
    case 0x000Eu:
    case 0x0010u:
        return 1;
    default:
        return 0;
    }
}

void Rastan_RopeEnterPlayerSwingState(RastanRopePlayerControl *player)
{
    if (player == 0)
        return;

    player->action1 = RAST_ROPE_PLAYER_ACTION_SWINGING;
    player->action2 = 0u;
    player->step1 = 0u;
}

/* XTRA2 distinguishes attachment distance from a signed-negative detach
 * stamp. Subtract stamps with native word wrap to measure the re-grab
 * lockout in game updates rather than host milliseconds. */
uint16_t Rastan_RopeMakeDetachStamp(uint16_t currentFrame)
{
    return (uint16_t)(currentFrame | RAST_ROPE_DETACH_STAMP_BIT);
}

uint16_t Rastan_RopeDetachAge(uint16_t currentFrame,
                                   uint16_t savedDetachStamp)
{
    return (uint16_t)(Rastan_RopeMakeDetachStamp(currentFrame) -
                      savedDetachStamp);
}

int Rastan_RopeRegrabLockoutExpired(uint16_t currentFrame,
                                         uint16_t savedDetachStamp)
{
    return Rastan_RopeDetachAge(currentFrame, savedDetachStamp) >=
           RAST_ROPE_REGRAB_LOCKOUT_UPDATES;
}
