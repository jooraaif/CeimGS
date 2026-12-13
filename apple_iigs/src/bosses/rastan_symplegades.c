/*
 CeimGS - Symplegades boss behavior

 Native Symplegades movement and attack routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include <stdint.h>
#include "rastan_symplegades.h"

const int16_t g_rastSymBoltVxLeft[5]  = { -6,-5,-4,-2,0 };
const int16_t g_rastSymBoltVxRight[5] = {  6, 5, 4, 2,0 };
const int16_t g_rastSymBoltVy[5]      = {  0,-4,-8,-10,-12 };

/*
 * Shipping DCB3:
 * - spell period 60 ticks
 * - active volley about 50 ticks
 * - proximity teleport threshold ~32 X units
 * - teleport sequence 34 ticks
 * - relocation ~96 X units
 *
 * Outgoing damage-channel audit:
 *
 * body/cast work record $EF24:
 *   +$0C = 8
 *   +$0E = 4
 *
 * five-bolt work record $F094:
 *   +$0C = 8
 *   +$0E = 0
 *
 * Shield halves the spell bolts; Mantle does not.
 */

/*
 * Collision timing:
 * - ordinary boss/body collision is active in ROAM $00 and FALL/LAND $06;
 * - CAST $02, INTRO $04 and TELEPORT $08 do not call the ordinary body collision helper;
 * - active spell bolts call $3FC1 once per update for at most the 50-update volley window.
 */

/*
 * AI selection:
 *   CAST is deterministic from the 60-tick bolt cycle; pre-decrement XTRA2==5
 *   enters Action1 $02, and active bolts begin when a tick starts at XTRA2==0.
 *   TELEPORT is deterministic in ROAM when |dx|<32; duration seed = 34.
 *   RNG & $001F == 0 only refreshes facing toward the player (1/32).
 */
