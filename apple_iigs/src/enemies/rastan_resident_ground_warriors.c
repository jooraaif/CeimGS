/*
 CeimGS - Resident ground warrior behavior

 Original warrior action definitions and movement data.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_resident_ground_warriors.h"

const uint16_t g_rastanGreenWarriorActionHandlers[8] = {
    0x9D8D, 0x9D93, 0x9E2D, 0x9E89,
    0x9ED7, 0x9F24, 0x9F6A, 0x9FBE
};

const uint16_t g_rastanSwordWarriorActionHandlers[9] = {
    0xA407, 0xA40D, 0xA4A7, 0xA503, 0xA551,
    0xA59E, 0xA5E4, 0xA638, 0xA67F
};

const uint16_t g_rastanSwordWarriorAction2Handlers[4] = {
    0xA69F, /* $00 decide */
    0xA7A8, /* $02 standing attack */
    0xA765, /* $04 jumping attack -- exact Y arc */
    0xA731  /* $06 low/crouched attack */
};

const uint16_t g_rastanGreenWarriorAttackShapes[10] = {
    0x0101,0x0101,0x0102,0x0103,0x0104,
    0x0104,0x0104,0x0103,0x0102,0x0101
};

const uint16_t g_rastanSwordWarriorAttackShapes[10] = {
    0x0201,0x0201,0x0202,0x0203,0x0204,
    0x0204,0x0204,0x0203,0x0202,0x0201
};

const int16_t g_rastanSwordWarriorJumpAttackYDelta[9] = {
    -16,-10,-6,-3,0,3,6,10,16
};

/*
 * Shipping correction from direct RASTAN1 bytes:
 *
 * The older forensic note had Action2 $02/$04 semantic names reversed.
 * `$03:A697` dispatches:
 *
 *   $02 -> $A7A8, stationary/standing collision path
 *   $04 -> $A765, which indexes the exact nine-word Y arc at $A794
 *
 * Therefore $04 is the jumping attack and $02 the standing attack.
 *
 * Both $02 and $1E are one-accepted-hit enemies. Constructor field $2BB1=48
 * is class state, not HP. Rewards remain 3 and 1 score units respectively.
 */
