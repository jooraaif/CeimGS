/*
 CeimGS - Weapon pickup definitions

 Original weapon pickup types, attributes and state definitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_weapon_pickups.h"

const uint16_t g_rastanBattleAxePickupShapes[4] = {
    0x006F, 0x0070, 0x0071, 0x0070
};

const uint16_t g_rastanMacePickupShapes[4] = {
    0x006C, 0x006D, 0x006E, 0x006D
};

const uint16_t g_rastanFireSwordPickupShapes[3] = {
    0x0072, 0x0073, 0x0074
};

/*
 * Shipping resident weapon pickups
 * =================================
 *
 * Constructors:
 *
 *   $03:5D7B -> type $0C Battle Axe
 *   $03:5DA6 -> type $0E Fire Sword
 *   $03:5DD1 -> type $16 Mace
 *
 * All three constructors:
 *   - allocate their dedicated DCB type;
 *   - set shapeSet = 2;
 *   - pass spawn X/Y and a caller parameter through the same placement helper.
 *
 * Permanent handlers:
 *
 *   $0C -> $03:626A
 *   $16 -> $03:631D
 *   $0E -> $03:63CE
 *
 * Axe and Mace are near-identical pickup controllers:
 *   - advance a 4-frame display cycle;
 *   - draw at the current DCB position;
 *   - run the common player-overlap pickup test;
 *   - on collection, write the resident player weapon selector;
 *   - trigger common pickup/HUD bookkeeping;
 *   - award score;
 *   - free the DCB and update the associated persistent/map flags.
 *
 * Exact selector writes:
 *
 *   Axe        -> $2FE9 = 1
 *   Mace       -> $2FE9 = 2
 *   Fire Sword -> $2FE9 = 3
 *
 * Exact score awards:
 *
 *   Axe        -> LDA #2 / JSR $3498
 *   Mace       -> LDA #3 / JSR $3498
 *   Fire Sword -> LDA #4 / JSR $3498
 *
 * Fire Sword differs in two important ways:
 *
 *   - its animation is a three-frame cycle rather than four frames;
 *   - after pickup it writes $00FF to $45F9.
 *
 * Follow-up owner audit resolves $45F9 as part of the packed persistent
 * object/stage-state region spanning $45F8..$45FA, not as a player weapon
 * runtime variable.  The stage-event owner at $4968/$49A8 manipulates
 * overlapping high-byte bits while creating/removing the type-$12 falling-rock
 * emitter.  Fire Sword pickup uses the neighboring/overlapping persistence
 * byte for its collected-placement state.
 *
 * No player attack, damage, projectile, or weapon-expiry path reads $45F9.
 *
 * Note the architectural separation from random item type $5C:
 *
 *   $0C/$0E/$16 = dedicated weapon DCB classes
 *   $5C          = 32-entry jewel/utility random-item class
 *
 * The exhaustive $5C table contains no Axe/Mace/Fire Sword entry.  Weapon
 * pickups therefore enter the world through their own constructors rather
 * than through the normal 32-slot random-item table.
 */
