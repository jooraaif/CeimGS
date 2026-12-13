/*
 CeimGS - Chimera and Kemmler behavior

 Original movement and attack state routines for the resident enemy.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_chimera_kemmler.h"

/*
 * Resident type-$26 dispatcher at $03:A922.
 */
const uint16_t g_rastanChimeraActionHandlers[8] = {
    0xA938, /* $00 fireball attack */
    0xA93E, /* $02 ground move */
    0xA9E0, /* $04 leap rise */
    0xAA5B, /* $06 leap fall */
    0xAACE, /* $08 ledge-fall start */
    0xAB1B, /* $0A ledge-fall continue / land */
    0xAB61, /* $0C step-up correction */
    0xABB5  /* $0E step settle */
};

/*
 * Attack animation table at $03:AD27.
 *
 * Handler $ABFC reads the old STEP1, increments it, then indexes this table.
 * When old STEP1 == 6 it enters the unique $28 constructor at $03:AC47.
 * At old STEP1 == 18 the attack terminates and Action1 returns to $02.
 */
const uint16_t g_rastanChimeraAttackShapes[18] = {
    0x0607, 0x0607, 0x0607,
    0x0608, 0x0608, 0x0608,
    0x0609, 0x0609, 0x0609, 0x0609, 0x0609, 0x0609,
    0x0608, 0x0608, 0x0608,
    0x0607, 0x0607, 0x0607
};

const int16_t g_rastanChimeraLeapRiseY[5] = {
    -3, -3, -2, -1, -1
};

const int16_t g_rastanChimeraLeapFallY[6] = {
    +1, +1, +1, +2, +2, +3
};

const int16_t g_rastanChimeraFallStartY[4] = {
    +1, +2, +3, +4
};

RastanChimeraFireballSpawn Rastan_ChimeraFireballSpawn(
    int facingNegative,
    int highLane)
{
    RastanChimeraFireballSpawn s;

    /*
     * Shipping RNG path:
     *
     *   JSR $D107
     *   AND #$0004
     *
     * so the raw variant is exactly 0 or 4.
     */
    uint16_t variant = highLane ? 4u : 0u;

    if (facingNegative)
    {
        /*
         * $AC58 path:
         *   child Action1 = variant
         *   child X = parent X - 12 + variant
         */
        s.childAction1 = variant;
        s.xOffset = (int16_t)(-12 + (int16_t)variant);
    }
    else
    {
        /*
         * $AC6D path:
         *   child Action1 = variant | 2
         *   child X = parent X + 12 - variant
         */
        s.childAction1 = (uint16_t)(variant | 2u);
        s.xOffset = (int16_t)(12 - (int16_t)variant);
    }

    /*
     * The same 0/4 value is popped into Y.
     * Zero leaves child Y at parent Y; nonzero subtracts $12 (=18).
     */
    s.yOffset = highLane ? -18 : 0;
    return s;
}

/*
 * State semantics recovered from the shipping handlers:
 *
 * $02 GROUND_MOVE
 *   - builds the type-$26 collision box via $AD4B
 *   - queries terrain/motion through $A2C9
 *   - clear result advances X by the signed direction field
 *   - other return classes enter $04, $08 or $0C
 *
 * $04/$06 LEAP
 *   - deterministic short two-part arc
 *   - both advance X by three times the signed direction field
 *
 * $08/$0A LEDGE FALL
 *   - $08 accelerates downward for four updates
 *   - $0A then adds +6 Y per update until $368C reports terrain contact
 *   - landing snaps Y to the authored ground grid and returns Action1 $02
 *
 * $0C/$0E STEP-UP TRANSITION
 *   - $0C repeats four-step upward adjustment groups using a counter
 *   - $0E performs a final four-step X/Y settle and returns Action1 $02
 *   - the path is selected by terrain-query result 2 and performs a binary-proven step/rise correction
 *
 * Common helper $AD7E performs nearby player/combat interaction checks.
 */


/*
 * Ground-query return map from $03:A2C9 as consumed by Action1 $02:
 *
 *   0: do not advance; update facing/orientation bookkeeping
 *   1: ordinary clear movement, X += signed direction
 *   2: enter Action1 $0C step-up correction
 *   3: enter Action1 $08 ledge-fall path
 *   4: enter Action1 $04 leap arc
 *
 * This map is proven from the caller branch chain:
 *
 *   DEC A / BMI
 *   BEQ -> ordinary advance
 *   DEC A / BEQ -> $0C
 *   DEC A / BEQ -> $08
 *   else -> $04
 *
 * and from $A2C9 itself:
 *
 *   result 3 is produced by the downward/forward empty-space scan,
 *   while result 4 is produced after a forward-shifted collision retest.
 */


/*
 * Ground-query return map from $03:A2C9 as consumed by Action1 $02:
 *
 *   0: do not advance; update facing/orientation bookkeeping
 *   1: ordinary clear movement, X += signed direction
 *   2: enter Action1 $0C step-up correction
 *   3: enter Action1 $08 ledge-fall path
 *   4: enter Action1 $04 leap arc
 *
 * Result 3 is produced by the downward/forward empty-space scan.
 * Result 4 is produced after a forward-shifted collision retest.
 * Result 2 carries an auxiliary count used by $0C for repeated Y correction.
 */
