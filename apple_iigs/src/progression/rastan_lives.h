/*
 CeimGS - Player lives interface

 Types and declarations for player lives.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_LIVES_H
#define RASTAN_LIVES_H

#include <stdint.h>

/* Shipping values initialized by RASTAN1. */
enum
{
    RASTAN_INITIAL_RESERVE_LIVES = 2,
    RASTAN_INITIAL_CREDITS       = 6,
    RASTAN_CONTINUE_RESERVE_LIVES = 2
};

typedef enum RastanDeathDecision
{
    RASTAN_DEATH_RESPAWN = 0,
    RASTAN_DEATH_OFFER_CONTINUE,
    RASTAN_DEATH_PLAYER_EXHAUSTED
} RastanDeathDecision;

/*
 * Shipping $2A37 counts reserve lives, not the currently active life.
 * A new player starts at 2, therefore gets three attempts before the
 * counter becomes negative and the continue path is entered.
 */
RastanDeathDecision Rastan_ConsumeReserveLife(int16_t *reserveLives,
                                              uint16_t credits);

/* Accepting continue spends one credit and restores two reserve lives. */
int Rastan_AcceptContinue(int16_t *reserveLives, uint16_t *credits);

/* Menu encoding stored at shipping $2A3B: 0 = one player, 1 = two players. */
int Rastan_IsTwoPlayerMode(uint16_t modeFlag);

/*
 * Alternating-player choice used after death in two-player mode.
 * Returns 0/1 for the player to restore, or -1 when both are exhausted.
 */
int Rastan_SelectPlayerAfterDeath(uint16_t currentPlayer,
                                  const int16_t reserveLives[2]);

#endif
