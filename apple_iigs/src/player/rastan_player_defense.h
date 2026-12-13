/*
 CeimGS - Player defense interface

 Types and declarations for player defense.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_DEFENSE_H
#define RASTAN_PLAYER_DEFENSE_H

#include <stdint.h>

typedef enum RastanDefenseMode
{
    RAST_DEFENSE_SHIELD = 0,
    RAST_DEFENSE_MANTLE = 1,
    RAST_DEFENSE_ARMOR  = 2
} RastanDefenseMode;

/*
 * Binary-safe names for the two player-damage channels in collision records.
 *
 * $02:3FC1 routes:
 *   record +$0C -> $02:38C8
 *   record +$0E -> $02:3857
 *
 * Shield protects channel +$0C.
 * Mantle protects channel +$0E.
 * Armor protects both.
 *
 * Do not globally rename these channels to "projectile" and "contact":
 * shipping projectiles exist on both sides of that semantic boundary.
 */
typedef enum RastanIncomingDamageChannel
{
    RAST_DAMAGE_CHANNEL_0C = 0,
    RAST_DAMAGE_CHANNEL_0E = 1,

    /* Compatibility aliases retained for older reconstructed code/comments. */
    RAST_DAMAGE_ATTACK_PROJECTILE = RAST_DAMAGE_CHANNEL_0C,
    RAST_DAMAGE_BODY_CONTACT      = RAST_DAMAGE_CHANNEL_0E
} RastanIncomingDamageChannel;

typedef struct RastanDefenseResult
{
    uint16_t damage;
    int16_t usesRemaining;
    uint16_t protectedHit;
    uint16_t expired;
} RastanDefenseResult;

int Rastan_DefenseProtects(
    RastanDefenseMode mode,
    RastanIncomingDamageChannel channel);

RastanDefenseResult Rastan_ApplyDefense(
    RastanDefenseMode mode,
    int16_t usesRemaining,
    RastanIncomingDamageChannel channel,
    uint16_t incomingDamage);

#endif
