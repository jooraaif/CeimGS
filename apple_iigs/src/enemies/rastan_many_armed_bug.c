/*
 CeimGS - Mantis behavior

 Native action definitions and attack sequences for the Many Armed Bug.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_many_armed_bug.h"

/* Shipping Action1 table at $03:B099. */
const uint16_t g_rastanManyArmedBugActionHandlers[8] = {
    0xB0A9, 0xB0B2, 0xB154, 0xB1B0,
    0xB1FE, 0xB24B, 0xB291, 0xB2E8
};

/* Type-$22 Action1 table at $03:B713. */
const uint16_t g_rastanBugProjectileActionHandlers[2] = {
    0xB729, 0xB774
};

/* Exact directional animation cycles. */
const uint16_t g_rastanBugProjectileLeftShapes[8] = {
    0x0325, 0x0324, 0x0323, 0x0322,
    0x0321, 0x0320, 0x031F, 0x0326
};

const uint16_t g_rastanBugProjectileRightShapes[8] = {
    0x0321, 0x0322, 0x0323, 0x0324,
    0x0325, 0x0326, 0x031F, 0x0320
};

/*
 * Shipping behavior summary
 * -------------------------
 *
 * Encounter entry $02:B059 subtracts 20 from Y before the inner
 * parent constructor $02:B05F:
 *   type = $20
 *   shapeSet = 2
 *   field $2BB1 = 48 (not used as HP by this class)
 *   Action1 = $02
 *   horizontal velocity/facing chosen from player X
 *
 * Parent handler $03:B093:
 *   eight Action1 states ($00..$0E)
 *   uses group-$03 multipart body/attack shapes
 *   dedicated attack layer creates type $22 at keyed animation steps
 *
 * Projectile creation at $03:B3BC:
 *   child type = $22
 *   child life = 12
 *   facing chooses left/right projectile state and X spawn offset
 *   parent attack substate chooses upper/lower Y spawn origin
 *
 * Projectile handler $03:B6CF:
 *   Action1 $00: animate and move X -= 3
 *   Action1 $02: mirrored animation and move X += 3
 *   terrain/impact path converts into common impact effect rather than
 *   remaining a persistent projectile.
 *
 * Player-hit audit: any accepted $3FC1 hit branches directly to the lethal\n * path; no subtraction from $2BB1 occurs.  Therefore the constructor value\n * 48 in $2BB1 is not HP for type $20.\n *\n * Parent lethal path at $03:B645:
 *   LDA #2
 *   JSR $3498
 * so the enemy awards 2 score units.
 */
