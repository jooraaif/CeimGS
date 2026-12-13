/*
 CeimGS - DCBSKEL enemy definitions

 Original Serpent, Goat Man and Skeleton action definitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbskel_enemies.h"

/* DCBSKEL $40 dispatcher at $03:EC40. */
const uint16_t g_rastanSnakeActionHandlers[9] = {
    0xEC56, 0xEC62, 0xECF8, 0xED51, 0xED9C,
    0xEDE6, 0xEE29, 0xEE7A, 0xEF20
};

/* $03:ECEC. */
const uint16_t g_rastanSnakeWalkShapes[8] = {
    0x0D00, 0x0D00, 0x0D01, 0x0D01,
    0x0D02, 0x0D02, 0x0D01, 0x0D01
};

/* $03:EF97. */
const uint16_t g_rastanSnakeAttackShapes[8] = {
    0x0D03, 0x0D03, 0x0D04, 0x0D04,
    0x0D04, 0x0D04, 0x0D03, 0x0D03
};

const int16_t g_rastanSnakeLeapRiseY[4] = { -4, -3, -2, -1 };
const int16_t g_rastanSnakeLeapFallY[4] = {  1,  2,  3,  4 };

/* DCBSKEL $4C dispatcher at $03:F1A5. */
const uint16_t g_rastanGoatActionHandlers[8] = {
    0xF1B5, 0xF1BB, 0xF255, 0xF2B1,
    0xF2FF, 0xF34C, 0xF392, 0xF3E6
};

/* $03:F245. */
const uint16_t g_rastanGoatWalkShapes[8] = {
    0x0F04, 0x0F04, 0x0F05, 0x0F05,
    0x0F06, 0x0F06, 0x0F05, 0x0F05
};

/* Single close-combat attack animation at $03:F623. */
const uint16_t g_rastanGoatAttackShapes[10] = {
    0x0F02, 0x0F03, 0x0F03, 0x0F03, 0x0F01,
    0x0F01, 0x0F03, 0x0F03, 0x0F03, 0x0F02
};

const int16_t g_rastanGoatLeapRiseY[4] = { -4, -3, -2, -1 };
const int16_t g_rastanGoatLeapFallY[4] = {  1,  2,  3,  4 };

/* DCBSKEL $62 dispatcher at $03:F739. $10 aliases $00. */
const uint16_t g_rastanSkeletonActionHandlers[10] = {
    0xF74D, 0xF753, 0xF7EE, 0xF850, 0xF8A4,
    0xF8F7, 0xF940, 0xF994, 0xF74D, 0xF9DB
};

/* Action1 $00/$10 secondary table at $03:FACE. */
const uint16_t g_rastanSkeletonAction2Handlers[4] = {
    0xFC66, /* proximity/random chooser */
    0xFB2B, /* attack A */
    0xFAD6, /* jumping attack */
    0xFBC2  /* low attack */
};

/* $03:F7DE. */
const uint16_t g_rastanSkeletonWalkShapes[8] = {
    0x1300, 0x1300, 0x1301, 0x1301,
    0x1302, 0x1302, 0x1301, 0x1301
};

/* $03:FB17; identical arc to DCBB $2A jumping melee attack. */
const int16_t g_rastanSkeletonJumpAttackY[9] = {
    -16, -10, -6, -3, 0, 3, 6, 10, 16
};

/*
 * $03:FAA2.  Each shipping shape is exactly four scanlines high.
 * $FA5B stacks them at four-line intervals to form the complete Spartoy.
 * In runtime drawing order the slices are $130C..$1317 (head to feet).
 */
const uint16_t g_rastanSkeletonSinkSlices[12] = {
    0x130C, 0x130D, 0x130E, 0x130F, 0x1310, 0x1311,
    0x1312, 0x1313, 0x1314, 0x1315, 0x1316, 0x1317
};

/*
 * $40 Snake
 * ---------
 * Constructor $EC00 allocates type $40, shape set 2 and writes $30 (48) to
 * generic DCB field $2BB1,X.  Full hit-path audit proves this is NOT HP for
 * Snake: neither $EF12 nor $F028 subtracts accepted player damage from it.
 * Action1 $02 and horizontal XTRA1 approximately +/-2 toward the player.
 *
 * The nine-entry Action1 table is a ground/leap/fall/terrain controller
 * closely related to the later humanoid controllers.  Walking cycles
 * $0D00/$0D01/$0D02.  The close combat chooser at $EF47 requires roughly
 * |dx| < 20 and |dy| < 50, then advances an eight-step strike animation
 * $0D03,$0D03,$0D04x4,$0D03,$0D03.
 *
 * Shipping group $0D pixels independently prove a long ground snake:
 * $0D00..$0D02 are travel poses; $0D03/$0D04 extend the front/head during
 * the strike.
 *
 * The dynamic collision record at $F055 is:
 *   bounds X -8..+8, Y -20..0, value 8, secondary field 4.
 *
 * Both player-hit paths are one-hit responses: accepted nonzero $3FC1
 * results proceed to destruction/score without any $2BB1 subtraction.
 *
 * Two decoded destruction exits carry different score arguments:
 *   $EFEF path -> LDA #3 / JSR $3498
 *   attack-overlap path at $EF2E -> LDA #2 / JSR $3498
 * Both then enter the resident destruction path.  Keep this as a shipping
 * state/path-dependent score quirk rather than collapsing it to one constant.
 *
 * The table's $10 target is $EF20, an interior attack-animation continuation
 * entry.  No direct $40-local store of Action1=$10 has yet been found; retain
 * it as a real dispatcher target but do not invent a higher-level trigger.
 *
 * $4C Goat Man
 * ------------
 * Constructor $F165 allocates type $4C, life 6, Action1 $02, horizontal
 * velocity +/-2 and facing from the player's X position.
 *
 * The eight Action1 states form the same compact ground/leap/fall/step
 * locomotion skeleton used by other IIgs humanoids. Ground animation is the
 * eight-shape 0F04/0F05/0F06 sequence above.
 *
 * Combat path $F42D has one close-range attack state rather than an Action2
 * jump table. The idle test at $F4CE uses approximately |dx| < 20 and
 * |dy| < 50, then advances the ten-step 0F02/0F03/0F01 attack sequence.
 *
 * The standard collision record at $F6DB carries bounds -2,+3,-15,+28 and
 * hit value 8. Decoded death exits at $F4BF and $F6C1 both award 4 score
 * units before common resident destruction.
 *
 * $62 Skeleton / Spartoy
 * ----------------------
 * Constructor $F6F9 allocates type $62, life 9, Action1 $02, velocity +/-2
 * and player-facing orientation.
 *
 * Its ten Action1 entries extend the Goat-style movement core with:
 *   $10 = exact alias of combat draw $00
 *   $12 = ground-sink / hold / rise special
 *
 * Combat uses a four-entry Action2 table and three melee forms. The $04
 * branch is a clearance-gated jumping attack with the same exact nine-step
 * vertical arc used by DCBB $2A. The $06 branch temporarily offsets Y by
 * +9 and restores -9, identifying it as the low attack form.
 *
 * The ordinary skeleton collision record at $FF74 has bounds
 * -3,+3,-15,+25 and hit value 8.
 *
 * Action1 $12 is selected by one random combat-choice branch at $FD1E. Entry
 * stores (random & $1F) + 8 in XTRA2, hence an exact hold count of 8..39.
 *
 * The three internal phases at $F9FC are:
 *   1) render while STEP2 grows by +4 to $16 (22);
 *   2) hold for the random XTRA2 count;
 *   3) render while STEP2 shrinks by -4, then restore Action1 $02.
 *
 * Pixel + renderer proof for the special:
 *   - final RNDASHPDATA group $13 records $130C..$1317 are twelve horizontal
 *     slices, each exactly four scanlines high;
 *   - $FA5B starts at Y = DCBPOSY + 2*STEP2 - 21;
 *   - it draws slices in the order $130C..$1317 at +4 Y each;
 *   - increasing STEP2 shifts the head downward and clips successively lower
 *     slices, until only the $130C head strip remains at ground height;
 *   - reversing STEP2 restores the slices upward.
 *
 * Therefore $12 is no longer merely "multipart retract/rebuild": it is the
 * binary- and pixel-proven Spartoy sink-into-ground evasion, random hidden/
 * head-only hold, and rise-back-out sequence.
 *
 * Action1 $12 contains no JSR $3FC1 collision call itself.
 *
 * Skeleton reward remains state-dependent:
 *   - Action2 $02 and jump $04 lethal path: 9 score units;
 *   - low attack $06 lethal path: 4 score units;
 *   - generic damage/death helper: 4 score units.
 */
