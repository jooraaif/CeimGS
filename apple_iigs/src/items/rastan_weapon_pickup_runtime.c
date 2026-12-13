/*
 CeimGS - Weapon pickup runtime

 Reconstruct native weapon pickup state and collection behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_weapon_pickup_runtime.h"
#include "../player/rastan_player_weapons.h"

int Rastan_WeaponPickupPlan(
    uint16_t dcbType,
    uint32_t currentScore,
    RastanWeaponPickupResult *out)
{
    RastanWeaponPickupResult r;

    r.durationTicks = Rastan_SpecialWeaponDuration(currentScore);
    r.fireSwordPackedState = 0u;
    r.writePackedState = 0u;
    r.requestPickupAudio = 1u;
    r.requestPersistentCleanup = 1u;
    r.requestFreeDcb = 1u;

    switch (dcbType)
    {
    case RAST_BATTLE_AXE_PICKUP_TYPE:
        r.weaponSelector = RAST_WEAPON_BATTLE_AXE;
        r.scoreAward = RAST_BATTLE_AXE_PICKUP_SCORE;
        break;

    case RAST_MACE_PICKUP_TYPE:
        r.weaponSelector = RAST_WEAPON_MACE;
        r.scoreAward = RAST_MACE_PICKUP_SCORE;
        break;

    case RAST_FIRE_SWORD_PICKUP_TYPE:
        r.weaponSelector = RAST_WEAPON_FIRE_SWORD;
        r.scoreAward = RAST_FIRE_SWORD_PICKUP_SCORE;
        r.writePackedState = 1u;
        r.fireSwordPackedState = RAST_FIRE_SWORD_PACKED_STATE_INIT;
        /* Shipping $63CE does not run the Axe/Mace four-lane cleanup. */
        r.requestPersistentCleanup = 0u;
        break;

    default:
        return 0;
    }

    if (out != 0)
        *out = r;
    return 1;
}
