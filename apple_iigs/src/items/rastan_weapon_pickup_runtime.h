/*
 CeimGS - Weapon pickup runtime interface

 Types and declarations for weapon pickup runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_WEAPON_PICKUP_RUNTIME_H
#define RASTAN_WEAPON_PICKUP_RUNTIME_H

#include <stdint.h>
#include "rastan_weapon_pickups.h"

typedef struct RastanWeaponPickupResult
{
    uint16_t weaponSelector;      /* shipping $2FE9 */
    uint16_t durationTicks;       /* shipping DP $A8 via $03:3C40 */
    uint16_t scoreAward;          /* argument to shipping $03:3498 */
    uint16_t fireSwordPackedState;/* $45F9 value when writePackedState != 0 */
    uint8_t writePackedState;
    union {
        uint8_t requestPickupAudio; /* Pass149: sampled $03:0087 A=$1091 */
        uint8_t requestPickupHud;   /* Pass20 compatibility spelling; not a HUD owner */
    };
    uint8_t requestPersistentCleanup;
    uint8_t requestFreeDcb;
} RastanWeaponPickupResult;

/*
 * Shipping-proven post-overlap consequences for dedicated weapon pickups.
 *
 * This deliberately starts AFTER the common player-overlap test succeeds.
 * It does not define pickup animation cadence or draw/overlap timing.
 */
int Rastan_WeaponPickupPlan(
    uint16_t dcbType,
    uint32_t currentScore,
    RastanWeaponPickupResult *out);

#endif
