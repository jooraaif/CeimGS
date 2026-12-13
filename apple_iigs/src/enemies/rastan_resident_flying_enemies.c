/*
 CeimGS - Resident flying enemy behavior

 Original flying enemy action definitions and movement data.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_resident_flying_enemies.h"

const uint16_t g_rastanWingedManHandler = 0xB875;
const uint16_t g_rastanBatHandler = 0xBDB3;
const uint16_t g_rastanFlyingPestHandler = 0xC32D;

const uint16_t g_rastanFlyingPestVariantSelectors[4] = {
    0x00, 0x08, 0x10, 0x18
};

/*
 * Exact 16-word shape table at shipping $03:C5BA.
 * The variant selector is used as a byte offset into this table.
 */
const uint16_t g_rastanFlyingPestShapeCycles[16] = {
    0x0094, 0x0095, 0x0096, 0x0095,
    0x0091, 0x0092, 0x0093, 0x0092,
    0x0E13, 0x0E14, 0x0E13, 0x0E14,
    0x0094, 0x0095, 0x0096, 0x0095
};

uint16_t Rastan_FlyingPestScoreUnits(uint16_t variantSelector)
{
    /*
     * Shipping $03:C54B path:
     *   A = 1
     *   if variant != 0: A++
     *   JSR $3498
     */
    return variantSelector == 0 ? 1 : 2;
}

/*
 * Shipping behavior summary
 * =========================
 *
 * $4E WINGED MAN
 * ----------------
 * Constructor $03:B835:
 *   type      = $4E
 *   shapeSet  = 2
 *   life      = 6
 *   Action1   = 2
 *   horizontal velocity/facing chosen from player X
 *
 * Handler $03:B875 has two Action1 modes:
 *
 *   $00 fast pursuit
 *       X += horizontal velocity * 2
 *       Y is steered toward the player in coarse +/-4 steps
 *       after 32 ticks -> Action1 $02
 *
 *   $02 fine pursuit
 *       X += horizontal velocity
 *       Y is steered toward the player in +/-1 steps
 *
 * The Action2/proximity layer is shared with the Bat architecture.  It
 * reorients flight based on player position and contains the incoming-hit
 * sequence.  Lethal damage awards 5 units through $3498 and enters the
 * common destruction path.
 *
 * $50 BAT
 * -------
 * Constructor $03:BD7F:
 *   type      = $50
 *   shapeSet  = 2
 *   life      = 3
 *   Action1   = 2
 *   horizontal velocity/facing chosen from player X
 *
 * Handler $03:BDB3 is a near-clone of $4E's two-mode flight controller:
 *
 *   $00 fast pursuit:
 *       X += velocity * 2
 *       coarse Y steering
 *       switches after 32 ticks
 *
 *   $02 fine pursuit:
 *       X += velocity
 *       fine Y steering
 *
 * The Bat uses its own graphics/multipart tables but the same structural
 * hit/death logic and also awards 5 score units on lethal damage.
 *
 * $5E SMALL FLYING PEST FAMILY
 * ----------------------------
 * Constructor at $03:C30E allocates type $5E and copies constructor-supplied
 * X/Y movement/spawn data plus a variant selector into the DCB.
 *
 * The family is structurally separate from $4E/$50:
 *
 *   - initializes signed X/Y velocity components;
 *   - uses randomized phase/timing;
 *   - reflects/reverses motion at bounds;
 *   - chooses graphics from four variant-selected 4-frame cycles;
 *   - uses common collision processing;
 *   - on a successful player hit, converts the current object to type $24
 *     (common impact/destruction spark) rather than following the larger
 *     enemy death pipeline.
 *
 * The hit-conversion path awards:
 *
 *   variant $00       -> 1 score unit
 *   variants $08/$10/$18 -> 2 score units
 *
 * Exact commercial species names for all four $5E variants remain open.
 */
