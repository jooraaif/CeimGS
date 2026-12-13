/*
 CeimGS - Graton boss behavior

 Native Graton movement and attack state transitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_graton.h"

/* Shipping DCB1 tables at $ED8C / $EDDA / $EE6A. */
const int16_t g_gratonHopUpY[4] = {
    -4, -3, -2, -1
};

const int16_t g_gratonHopDownY[4] = {
    +1, +2, +3, +4
};

const int16_t g_gratonLeapUpY[8] = {
    -15, -13, -12, -10, -8, -6, -3, -1
};

/*
 * Outgoing damage-channel audit:
 *
 * body/halberd work record $F370:
 *   +$0C = 8   (Shield/Armor-protected)
 *   +$0E = 4   (Mantle/Armor-protected)
 *
 * falling-knife work record $F4A6:
 *   +$0C = 8
 *   +$0E = 0
 *
 * Therefore Shield halves the knife volley; Mantle does not.
 */

/*
 * Collision timing:
 * - general body collision is active in every normal Action1 state except INTRO $0C;
 * - dedicated Action2 $02 halberd collision is live on all 9 steps (0..8);
 * - warning/pre-volley knife graphics do not collide;
 * - falling knives call $3FC1 every active update once countdown reaches zero.
 */

/*
 * AI selection:
 *   close thrust: |dx|<50, |dy|<50 and (RNG & $0007)==0 -> 1/8
 *   long cycle: independent second RNG with (RNG & $1730)==0 -> 1/64
 */
