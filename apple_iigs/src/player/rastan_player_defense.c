/*
 CeimGS - Player defense

 Reconstruct native defensive state and damage-related calculations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_defense.h"

int Rastan_DefenseProtects(
    RastanDefenseMode mode,
    RastanIncomingDamageChannel channel)
{
    if (channel == RAST_DAMAGE_CHANNEL_0C)
        return mode != RAST_DEFENSE_MANTLE;

    return mode != RAST_DEFENSE_SHIELD;
}

RastanDefenseResult Rastan_ApplyDefense(
    RastanDefenseMode mode,
    int16_t usesRemaining,
    RastanIncomingDamageChannel channel,
    uint16_t incomingDamage)
{
    RastanDefenseResult r;

    r.damage = incomingDamage;
    r.usesRemaining = usesRemaining;
    r.protectedHit = 0;
    r.expired = 0;

    if (usesRemaining < 0)
        return r;

    if (!Rastan_DefenseProtects(mode, channel))
        return r;

    /* Protection is a finite hit budget, not a time-based invulnerability
     * window. Only an eligible channel consumes a use; odd damage
     * rounds down through the native logical shift. */
    r.damage = (uint16_t)(incomingDamage >> 1);
    r.protectedHit = 1;

    --r.usesRemaining;
    if (r.usesRemaining == 0)
    {
        --r.usesRemaining; /* shipping 0 -> $FFFF inactive sentinel */
        r.expired = 1;
    }

    return r;
}

/*
 * Channel proof
 * =============
 *
 * $02:3FC1 reads collision-record +$0C and calls $02:38C8.
 * $02:3FC1 reads collision-record +$0E and calls $02:3857.
 *
 * $38C8 protects modes 0 and 2:
 *   Shield / Armor protect channel +$0C.
 *
 * $3857 protects modes 1 and 2:
 *   Mantle / Armor protect channel +$0E.
 *
 * The class audit proves that semantic names such as "projectile channel"
 * are too strong:
 *
 *   +$0C examples:
 *       Green Warrior attack 8
 *       DCBB $2A weapon attack 8/12/8
 *       Winged Man / Bat active attack 12
 *
 *   +$0E examples:
 *       ordinary enemy body/contact 4
 *       Chimera fireball 12
 *       Many Armed Bug projectile 12
 *       Medusa gas 12
 *       scripted fire $68 8
 *       falling rock $14 8
 *
 * Generic reconstruction therefore keeps the binary-safe channel names.
 */
