/*
 CeimGS - New game initialization

 Reconstruct original new-game state initialization and reset.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_new_game_reset.h"

#include <stddef.h>

void Rastan_NewGameReset(RastanNewGameState *s,
                              const RastanNewGameHooks *hooks)
{
    if (s == NULL)
        return;

    /* $02:00E3..$00E8 */
    s->pollGateWord = RASTAN_POLL_GATE_RESET_VALUE;
    s->dp66 = 0;
    s->dp68 = 0;

    /* $00EA */
    s->dp28 = UINT16_C(0x2222);

    /* $00EF..$00F5: literal transient store followed by STZ. */
    s->phaseIndex = UINT16_C(1);
    s->phaseIndex = UINT16_C(0);

    /* $00F8..$0103 */
    s->phaseAuxState = UINT16_C(1);
    s->dp44 = 0;
    s->equippedWeapon = 0;
    s->dpA8 = UINT16_C(0xFFFF);

    /* $0108..$011A */
    s->reserveLives = UINT16_C(2);
    s->raw2A57 = UINT16_C(2);
    s->raw2A59 = UINT16_C(2);
    s->playerHealth = UINT16_C(0x0030);

    /* $011A..$0120 */
    s->dpA4 = 0;
    s->dpA0 = 0;
    s->dpA2 = 0;

    /* $0120..$012F */
    s->raw45E3 = UINT16_C(0xFFFF);
    s->ringTimer = UINT16_C(0xFFFF);
    s->necklaceTimer = UINT16_C(0xFFFF);
    s->rodTimer = UINT16_C(0xFFFF);

    /* $012F..$013C */
    s->scoreLow = 0;
    s->scoreHigh = 0;
    s->extraLifeProgress = 0;
    s->dp58 = UINT16_C(0xFFFF);
    s->dp5A = UINT16_C(0xFFFF);

    /* $013C..$0163: saved-player/session lanes cleared individually. */
    s->activePlayer = 0;
    s->raw2A3F = 0;
    s->raw2A41 = 0;
    s->raw2A47 = 0;
    s->raw2A49 = 0;
    s->raw2A43 = 0;
    s->raw2A45 = 0;
    s->raw2A53 = 0;
    s->raw2A55 = 0;
    s->raw2A4B = 0;
    s->raw2A4D = 0;
    s->raw2A4F = 0;
    s->raw2A51 = 0;

    /* $0163..$016F */
    s->credits = UINT16_C(6);
    s->raw2A5B = UINT16_C(6);
    s->raw2A5D = UINT16_C(6);

    /* $016F */
    if (hooks != NULL && hooks->rawD179 != NULL)
        hooks->rawD179(hooks->user);

    /* $0172..$0178 */
    s->dpB0 = 0;
    s->dpB2 = 0;
    s->dpAC = 0;
    s->dpAE = 0;

    /* $017A */
    if (hooks != NULL && hooks->raw099D != NULL)
        hooks->raw099D(hooks->user);
}
