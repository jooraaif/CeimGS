/*
 CeimGS - New game initialization interface

 Types and declarations for new game initialization.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_NEW_GAME_RESET_H
#define RASTAN_NEW_GAME_RESET_H

#include <stdint.h>

#include "rastan_poll_gate_state.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Final retail RASTAN1 new-game/session reset at $02:00E3..$017C.
 *
 * Strong names are used only where later shipping-binary passes already proved
 * them.  Unresolved direct-page / $2Axx words remain address-named.
 */
typedef struct RastanNewGameState
{
    union { uint16_t pollGateWord; uint16_t raw2A35; }; /* $2A35: Pass143 direct-access poll gate */
    uint16_t dp66;
    uint16_t dp68;
    uint16_t dp28;

    uint16_t phaseIndex;      /* $2A2D */
    uint16_t phaseAuxState;   /* $2A2F */
    uint16_t dp44;
    uint16_t equippedWeapon;  /* $2FE9, raw equipment selector */
    uint16_t dpA8;

    uint16_t reserveLives;    /* $2A37 */
    uint16_t raw2A57;
    uint16_t raw2A59;
    uint16_t playerHealth;    /* slot-0 $2BB1 */

    uint16_t dpA4;
    uint16_t dpA0;
    uint16_t dpA2;

    uint16_t raw45E3;
    uint16_t ringTimer;       /* $45E7 */
    uint16_t necklaceTimer;   /* $45E9 */
    uint16_t rodTimer;        /* $45EB */

    uint16_t scoreLow;        /* DP $5C */
    uint16_t scoreHigh;       /* DP $5E */
    union { uint16_t extraLifeProgress; uint16_t extraLifeAccum; }; /* DP $64; old name compatibility */
    uint16_t dp58;
    uint16_t dp5A;

    uint16_t activePlayer;    /* $2A3D */
    uint16_t raw2A3F;
    uint16_t raw2A41;
    uint16_t raw2A47;
    uint16_t raw2A49;
    uint16_t raw2A43;
    uint16_t raw2A45;
    uint16_t raw2A53;
    uint16_t raw2A55;
    uint16_t raw2A4B;
    uint16_t raw2A4D;
    uint16_t raw2A4F;
    uint16_t raw2A51;

    uint16_t credits;         /* $2A39 */
    uint16_t raw2A5B;
    uint16_t raw2A5D;

    uint16_t dpB0;
    uint16_t dpB2;
    uint16_t dpAC;
    uint16_t dpAE;
} RastanNewGameState;

typedef void (*RastanNewGameRawServiceFn)(void *user);

typedef struct RastanNewGameHooks
{
    /* Shipping JSR $D179 after the main state publication. */
    RastanNewGameRawServiceFn rawD179;
    /* Shipping JSR $099D after clearing DP $B0/$B2/$AC/$AE. */
    RastanNewGameRawServiceFn raw099D;
    void *user;
} RastanNewGameHooks;

/*
 * Apply the exact retail write order represented by $02:00E3..$017C.
 * The transient phaseIndex write 1 -> 0 is preserved in the implementation.
 */
void Rastan_NewGameReset(RastanNewGameState *state,
                              const RastanNewGameHooks *hooks);

#ifdef __cplusplus
}
#endif

#endif
