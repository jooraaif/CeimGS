/*
 CeimGS - Player lives

 Reconstruct the original remaining-life state and updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_lives.h"

RastanDeathDecision Rastan_ConsumeReserveLife(int16_t *reserveLives,
                                              uint16_t credits)
{
    if (reserveLives == 0)
        return RASTAN_DEATH_PLAYER_EXHAUSTED;

    --*reserveLives;
    if (*reserveLives >= 0)
        return RASTAN_DEATH_RESPAWN;

    if (credits != 0)
        return RASTAN_DEATH_OFFER_CONTINUE;

    return RASTAN_DEATH_PLAYER_EXHAUSTED;
}

int Rastan_AcceptContinue(int16_t *reserveLives, uint16_t *credits)
{
    if (reserveLives == 0 || credits == 0 || *credits == 0)
        return 0;

    --*credits;
    *reserveLives = RASTAN_CONTINUE_RESERVE_LIVES;
    return 1;
}

int Rastan_IsTwoPlayerMode(uint16_t modeFlag)
{
    return modeFlag != 0;
}

int Rastan_SelectPlayerAfterDeath(uint16_t currentPlayer,
                                  const int16_t reserveLives[2])
{
    uint16_t other;

    if (reserveLives == 0)
        return -1;

    currentPlayer &= 1u;
    other = currentPlayer ^ 1u;

    if (reserveLives[other] >= 0)
        return (int)other;
    if (reserveLives[currentPlayer] >= 0)
        return (int)currentPlayer;

    return -1;
}
