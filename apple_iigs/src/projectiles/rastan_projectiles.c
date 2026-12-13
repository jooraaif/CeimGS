/*
 CeimGS - Projectile definitions

 Original projectile types, state and behavior definitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_projectiles.h"

/*
 * Fire Sword projectile ($10)
 * ---------------------------
 *
 * Fire-Sword-only player attack branches test equipped weapon selector
 * $2FE9 == 3 before entering this creation path.
 *
 * Direction selection is made by those surrounding attack branches:
 *
 *   normal horizontal attack -> $00/$02 according to facing
 *   upward attack            -> $04
 *   downward attack          -> $06
 *
 * Entry $8A40 additionally requires attack substep $2D91 == 8 before
 * allocation.  The downward path reaches the allocation body at $8A49 from
 * its own keyed attack phase, so $8A40 itself must not be misread as the
 * weapon-identity guard.
 *
 * Constructor/allocation body:
 *   type = $10
 *   effect/animation step = 0
 *   lifetime counter = 0
 *   direction selector is copied from the player attack path
 *
 * Handler $03:8A74:
 *   - STEP advances by 2 and wraps at 8;
 *   - the four-step visual cycle is $0069,$006B,$0069,$006B;
 *   - lifetime counter increments once per update;
 *   - at 20 updates the object is freed and $6C decremented ($8AD4).
 *
 * Direction dispatch:
 *
 *   $00 left  -> terrain probe, then X -= 8
 *   $02 right -> terrain probe, then X += 8
 *   $04 up    -> terrain probe, then Y -= 14
 *   $06 down  -> terrain probe, then Y += 14
 *
 * A blocking terrain result on any direction takes the same conversion path:
 *
 *   type = $24
 *   effect step = 0
 *
 * then returns to DODCBS ($8ADF..$8AEE); the shared impact handler
 * executes on its next scheduled update, not in this call.
 */
const uint16_t g_rastanFireSwordShapes[4] = {
    0x0069, 0x006B, 0x0069, 0x006B
};

/*
 * Chimera/Kemmler fireball ($28)
 * ------------------------------
 * Shared resident handler at $03:AE2D.
 *
 * Action1 table at $03:AE78:
 *   $00 -> $AE94  left, lower/faster arc
 *   $02 -> $AEA5  right, lower/faster arc
 *   $04 -> $AEB6  left, higher/slower arc
 *   $06 -> $AEC7  right, higher/slower arc
 *   $08 -> $AED8  vertical drop until terrain impact
 *
 * The four ballistic modes use 20 two-byte trajectory entries. STEP1 advances
 * by 2 bytes per update. When STEP1 reaches $28, the handler switches to $08.
 */

const int16_t g_rastanFireballYDelta[RAST_FIREBALL_ARC_TICKS] = {
    0, 0,
    1, 1, 1,
    2, 2, 2,
    3, 3, 3,
    4, 4, 4,
    5, 5, 5,
    6, 6, 6
};

const int16_t g_rastanFireballXLeftLow[RAST_FIREBALL_ARC_TICKS] = {
    -6,-6,-6,-5,-5,-5,-4,-4,-4,-3,
    -3,-3,-2,-2,-2,-1,-1,-1, 0, 0
};

const int16_t g_rastanFireballXRightLow[RAST_FIREBALL_ARC_TICKS] = {
     6, 6, 6, 5, 5, 5, 4, 4, 4, 3,
     3, 3, 2, 2, 2, 1, 1, 1, 0, 0
};

const int16_t g_rastanFireballXLeftHigh[RAST_FIREBALL_ARC_TICKS] = {
    -5,-5,-4,-4,-4,-4,-3,-3,-3,-2,
    -2,-2,-2,-2,-1,-1,-1,-1, 0, 0
};

const int16_t g_rastanFireballXRightHigh[RAST_FIREBALL_ARC_TICKS] = {
     5, 5, 4, 4, 4, 4, 3, 3, 3, 2,
     2, 2, 2, 2, 1, 1, 1, 1, 0, 0
};

const uint16_t g_rastanFireballArcShapes[RAST_FIREBALL_ARC_TICKS] = {
    0x060D,0x060D,0x060D,0x060D,0x060D,
    0x060E,0x060E,0x060E,0x060E,0x060E,
    0x060F,0x060F,0x060F,0x060F,0x060F,
    0x0610,0x0610,0x0610,0x0610,0x0610
};

/*
 * After the ballistic phase, Action1 $08:
 *
 *   - checks terrain using the same resident collision helper family;
 *   - if clear, Y += 6;
 *   - toggles STEP1 between 0 and 2;
 *   - renders alternating shapes $0611/$0612;
 *   - on terrain contact converts the object to type $24 and dispatches the
 *     common impact/destruction effect.
 *
 * The left/right ballistic handlers use the matching horizontal collision
 * query before integrating their X delta. A blocking hit also converts
 * directly to type $24.
 *
 * No allocator call constructs #$002E; $2E remains a dead dispatch alias.
 */
