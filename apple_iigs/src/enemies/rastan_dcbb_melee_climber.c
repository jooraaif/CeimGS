/*
 CeimGS - Climbing warrior behavior

 Original melee and climbing action definitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbb_melee_climber.h"

const uint16_t g_rastanDcbbMeleeClimberActionHandlers[12] = {
    0xF0BD, 0xF0C3, 0xF180, 0xF1F7, 0xF260, 0xF2C2,
    0xF31A, 0xF37D, 0xF0BD, 0xF3D3, 0xF474, 0xF563
};

const uint16_t g_rastanDcbbMeleeClimberAction2Handlers[4] = {
    0xF846, /* proximity/combat decision */
    0xF634, /* stationary nine-step melee attack */
    0xF5D0, /* jumping nine-step melee attack */
    0xF70A  /* low/crouched nine-step melee attack */
};

const uint16_t g_rastanDcbbRopeUpShapes[7] = {
    0x0715, 0x0715, 0x0716, 0x0716, 0x0717, 0x0717, 0x0718
};

const uint16_t g_rastanDcbbRopeDownShapes[7] = {
    0x0718, 0x0718, 0x0717, 0x0717, 0x0716, 0x0716, 0x0715
};

/* $03:F955, indexed by attack STEP1. */
const uint16_t g_rastanDcbbStandingAttackShapes[9] = {
    0x0700, 0x0702, 0x0704, 0x0705, 0x0705,
    0x0705, 0x0703, 0x0701, 0x0700
};

/* $03:F620. Added successively; sum is zero. */
const int16_t g_rastanDcbbJumpAttackYDelta[9] = {
    -16, -10, -6, -3, 0, 3, 6, 10, 16
};

/* $03:F82E. */
const uint16_t g_rastanDcbbLowAttackShapes[9] = {
    0x070E, 0x0710, 0x0712, 0x0713, 0x0713,
    0x0713, 0x0711, 0x070F, 0x070E
};

/*
 * Collision record at $03:FC9E:
 *   +00 base X, +02 base Y,
 *   +04 -3, +06 +3, +08 -15, +0A +25,
 *   +0C XTRA2-selected damage, +0E 4.
 * Resident $03:3FC1 uses +00..+0A for rectangle overlap and consumes +0C
 * only after overlap succeeds.
 */
const RastanDcbbCollisionBox g_rastanDcbbMeleeCollisionBox = {
    -3, 3, -15, 25
};

uint16_t Rastan_DcbbMeleeDamage(uint16_t xtra2)
{
    switch (xtra2)
    {
    case 0: return 8;
    case 2: return 12;
    case 4: return 8;
    default: return 0;
    }
}

/*
 * Shipping behavior summary
 * -------------------------
 * Constructor $F04C/$F051/$F056 -> one DCB type $2A, life 6, Action1 $02,
 * XTRA2 0/2/4, horizontal direction approximately +/-2.
 *
 * Ground state $02 recognizes final .FLG bit $1000 through $FA63; result 5
 * enters $12.  $12/$14/$16 implement stationary-rope attach, centering and
 * climbing; X is snapped to (X & $FFF0) | 8 and climb speed is Y +/-= 2.
 *
 * Action2 chooser $F846 requires |playerX-enemyX| < 26 and
 * |playerY-enemyY| < 50. Random AND #$0006 selects three close-combat forms:
 *
 *   $02 / $F634 = stationary nine-step melee attack.
 *   $04 / $F5D0 = jumping nine-step melee attack. Entry is guarded by the
 *                  $FC32/$37B1 clearance test. Y deltas are
 *                  -16,-10,-6,-3,0,+3,+6,+10,+16.
 *   $06 / $F70A = low/crouched nine-step melee attack. Entry moves Y +13;
 *                  completion restores Y -13.
 *
 * All three use the same PARENT/BODY rectangle, X -3..+3 and Y -15..+25
 * relative to the current collision origin. The low attack moves that common
 * body rectangle with its temporary +13 Y origin shift.
 *
 * No attack allocates a projectile DCB. $FB2B composes the XTRA2-selected
 * Sword/Axe/Mace attachment AND builds the frame/FACE/variant-dependent
 * secondary weapon hitbox at $FCB0. Thus weapon reach differs even though the
 * parent body rectangle does not. $F840 supplies secondary damage 8/12/8.
 *
 * All variants have the same life and reward/death architecture. The decoded
 * exits at $F6FE, $F7D8 and $FA56 each execute LDA #4 / JSR $3498, then use
 * the common resident destruction path ($397C/$33F7). Thus all three weapon
 * variants award 4 score units.
 */
