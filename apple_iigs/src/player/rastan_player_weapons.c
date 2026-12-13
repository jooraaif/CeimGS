/*
 CeimGS - Player weapons

 Reconstruct weapon state, duration and offensive attributes.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_weapons.h"

const uint16_t g_rastanPlayerWeaponDamage[4] = {
    3, /* default sword */
    6, /* Battle Axe */
    3, /* Mace */
    6  /* Fire Sword */
};

const uint16_t
g_rastanPlayerWeaponAttackShapes[4][RAST_WEAPON_ATTACK_FRAME_COUNT] = {
    /* default sword: $02:85D0 */
    { 0x0044,0x0046,0x0048,0x0049,0x0049,0x0049,0x0047,0x0045 },

    /* Battle Axe: $02:85E0 */
    { 0x004B,0x004D,0x004F,0x0050,0x0050,0x0050,0x004E,0x004C },

    /* Mace: $02:85F0 */
    { 0x0052,0x0054,0x0056,0x0057,0x0057,0x0057,0x0055,0x0053 },

    /* Fire Sword: $02:8600 */
    { 0x0059,0x005E,0x0060,0x0062,0x0063,0x0064,0x005F,0x005D }
};

/*
 * Geometry decoding
 * -----------------
 *
 * Each shipping 64-byte block contains four 8-word arrays:
 *
 *   x0
 *   width
 *   y0
 *   height
 *
 * The player attack builder converts those into component endpoints:
 *
 *   x1 = x0 + width
 *   y1 = y0 + height
 *
 * IMPORTANT: these are not the final player-relative melee rectangle.
 * Shipping $02:8221 first constructs a moving per-frame weapon origin from
 * $8610/$8620/$8630 and then adds these block components.  The exact final
 * $8B52/$8B54/$8B56/$8B58 producer is reconstructed by
 * rastan_player_attack_geometry.c (Pass 45).
 *
 * The code chooses facing-specific block pointers from tables at
 * $02:8438/$8440:
 *
 *   Sword:      $8450 / $8490
 *   Battle Axe: $84D0 / $8510
 *   Mace:       $8550 / $8590
 *   Fire Sword: $8450 / $8490
 *
 * Fire Sword therefore shares the default sword's melee reach geometry.
 */

const RastanAttackRectStep
g_rastanPlayerAttackRectFacingA[4][RAST_WEAPON_ATTACK_FRAME_COUNT] = {
    /* Sword / Fire-Sword geometry block $8450 */
    {
        {-3,-1,-24,-11}, {-3, 5,-2, 7}, {-3, 3,-3, 0}, {-12,-4,-5,-1},
        {-12,-4,-5,-1}, {-12,-4,-5,-1}, {-4, 1,-4,-2}, {-5, 3,-18,-10}
    },

    /* Axe block $84D0 */
    {
        {-4,-1,-25,-12}, {-8, 9,-2, 1}, {-6,-1,-5, 3}, {-16,-8,-5,-1},
        {-16,-8,-5,-1}, {-16,-8,-5,-1}, {-2, 4,-4, 3}, {-7, 6,-24,-16}
    },

    /* Mace block $8550 */
    {
        {-3,-1,-29,-16}, {-8, 7,-18,-14}, {-8,-3,-6,12}, {-31,-23,-5,-1},
        {-31,-23,-5,-1}, {-31,-23,-5,-1}, {-4, 8,-6, 4}, {-7, 1,-14,-7}
    },

    /* Fire Sword == default sword geometry */
    {
        {-3,-1,-24,-11}, {-3, 5,-2, 7}, {-3, 3,-3, 0}, {-12,-4,-5,-1},
        {-12,-4,-5,-1}, {-12,-4,-5,-1}, {-4, 1,-4,-2}, {-5, 3,-18,-10}
    }
};

const RastanAttackRectStep
g_rastanPlayerAttackRectFacingB[4][RAST_WEAPON_ATTACK_FRAME_COUNT] = {
    /* Sword / Fire-Sword geometry block $8490 */
    {
        {-2, 1,-24,-11}, {-8,-5,-2, 7}, {-6,-3,-3, 0}, {-8, 4,-5,-1},
        {-8, 4,-5,-1}, {-8, 4,-5,-1}, {-5,-1,-4,-2}, {-8,-3,-18,-10}
    },

    /* Axe block $8510 */
    {
        {-3, 1,-25,-12}, {-17,-9,-2, 1}, {-5, 1,-5, 3}, {-8, 8,-5,-1},
        {-8, 8,-5,-1}, {-8, 8,-5,-1}, {-6,-4,-4, 3}, {-13,-6,-24,-16}
    },

    /* Mace block $8590 */
    {
        {-2, 1,-29,-16}, {-15,-7,-18,-14}, {-5, 3,-6,12}, {-8,23,-5,-1},
        {-8,23,-5,-1}, {-8,23,-5,-1}, {-12,-8,-6, 4}, {-8,-1,-14,-7}
    },

    /* Fire Sword == default sword geometry */
    {
        {-2, 1,-24,-11}, {-8,-5,-2, 7}, {-6,-3,-3, 0}, {-8, 4,-5,-1},
        {-8, 4,-5,-1}, {-8, 4,-5,-1}, {-5,-1,-4,-2}, {-8,-3,-18,-10}
    }
};

uint16_t Rastan_SpecialWeaponDuration(uint32_t score)
{
    /*
     * Shipping $02:3C40.
     *
     * The game stores this result in direct-page $A8 when Axe, Mace, or
     * Fire Sword is collected.  The player update decrements $A8 once per
     * frame; on expiry it clears equipped-weapon selector $2FE9 back to zero.
     */
    if (score >= 10000u)
        return 1350u;
    if (score >=  6000u)
        return 1200u;
    if (score >=  3000u)
        return 1050u;
    if (score >=  1000u)
        return  900u;
    return 750u;
}

/*
 * Player weapon-state proof summary
 * =================================
 *
 * $2FE9 -- equipped weapon selector
 * ---------------------------------
 * Direct pickup writes:
 *
 *   $0C Axe        -> 1
 *   $16 Mace       -> 2
 *   $0E Fire Sword -> 3
 *
 * Player attack code at $02:8260/$02:82C5/$02:8306/$02:8379/$02:8640/$02:8876/... uses
 * $2FE9 to select weapon-specific shapes, geometry and damage.
 *
 * The main player update near $8B9F clears $2FE9 when direct-page $A8 expires.
 *
 *
 * $2D91 -- attack animation/substep cursor
 * ----------------------------------------
 * This word is repeatedly:
 *
 *   - reset to zero when an attack is selected/finished;
 *   - incremented by two in attack handlers;
 *   - used as an even byte offset into attack shape/geometry tables.
 *
 * $02:8A40 compares $2D91 against 8 before creating a Fire Sword projectile.
 * Therefore that compare is an attack-frame gate, not a weapon-identity test.
 *
 *
 * $A8 -- special-weapon lifetime
 * --------------------------------
 * All three special-weapon pickups call $3C40 and store its returned duration
 * in direct-page $A8.
 *
 * Player update:
 *
 *   if $A8 >= 0:
 *       --$A8
 *       if $A8 == 0:
 *           $2FE9 = 0
 *           --$A8       // leaves inactive sentinel negative
 *
 *
 * $45F9 -- auxiliary packed state, exact semantic still open
 * -----------------------------------------------------------
 * Fire Sword pickup writes $00FF to $45F9.
 *
 * Full resident audit finds only two other $45F9 accesses:
 *
 *   $4982: TSB #$FF00,$45F9
 *   $49B6: TRB #$FF00,$45F9
 *
 * Those occur in a separate setup/teardown path and affect the high byte.
 * Nearby 16-bit access to $45F8 overlaps the low byte of $45F9, proving this
 * region is packed/overlapping state rather than a simple standalone timer.
 *
 * Keep the exact semantic unresolved until the $4968/$49A8 owner path is
 * identified.
 */
