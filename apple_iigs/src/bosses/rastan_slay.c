/*
 CeimGS - Slay boss behavior

 Native Slay state and attack routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_slay.h"

const int16_t g_slayAscend6Y[6] = {-18,-15,-12,-9,-6,-3};
const int16_t g_slayDescend6Y[6] = {3,6,9,12,15,18};
const int16_t g_slayLeap8Y[8] = {-15,-13,-11,-9,-7,-5,-3,-1};

/*
 * Outgoing damage-channel audit:
 *
 * body/sword work record $F3BC:
 *   +$0C = 8
 *   +$0E = 4
 *
 * recurring orb work record $F508:
 *   +$0C = 8
 *   +$0E = 0
 *
 * Shield halves the orb volley; Mantle does not.
 */

/*
 * Collision timing:
 * - Action2 $02 sword sequence has 4 steps;
 * - descriptor steps 0..2 are $8000-disabled;
 * - only step 3 has a live sword rectangle;
 * - each orb starts colliding on its spawn tick and calls $3FC1 every active update.
 */

/*
 * AI selection:
 *   sword: deterministic when |dx|<25 and |dy|<50;
 *          following RNG bit15 selects retained-base vs Action1 $0E airborne form.
 *   takeoff: while ground-base/no Action2 and |dx|>=64,
 *            (RNG & $00F0)==0 -> 1/16 -> Action1 $10.
 */
