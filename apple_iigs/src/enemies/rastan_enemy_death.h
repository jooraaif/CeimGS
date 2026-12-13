/*
 CeimGS - Enemy death handling interface

 Types and declarations for enemy death handling.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_ENEMY_DEATH_H
#define RASTAN_ENEMY_DEATH_H

#include <stdint.h>

enum
{
    RAST_RANDOM_DROP_TYPE = 0x5C,
    RAST_RANDOM_DROP_SLOTS = 32,
    RAST_RANDOM_DROP_MASK = 0x007E,
    RAST_RANDOM_DROP_THRESHOLD = 0x0040
};

typedef enum RastanDeathPolicy
{
    RAST_DEATH_RANDOM_DROP_THEN_EXPLOSION,
    RAST_DEATH_EXPLOSION_NO_RANDOM_DROP,
    RAST_DEATH_IMPACT_CONVERSION,
    RAST_DEATH_CLASS_SPECIFIC
} RastanDeathPolicy;

/*
 * Shipping $03:397C:
 *
 *   r = RNG & $007E
 *   if r >= $40: no item
 *   else:
 *       spawn type $5C
 *       child Action1 = r
 *
 * On a successful drop, Action1 is 0,2,...,62 and therefore maps directly
 * to random-item table index Action1/2.
 */
int Rastan_RandomDropIndex(uint16_t randomValue);

/* Proven common death policy for reconstructed enemy classes. */
RastanDeathPolicy Rastan_EnemyDeathPolicy(uint16_t dcbType);

#endif
