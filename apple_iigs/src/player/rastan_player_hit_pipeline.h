/*
 CeimGS - Player hit pipeline interface

 Types and declarations for player hit pipeline.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_HIT_PIPELINE_H
#define RASTAN_PLAYER_HIT_PIPELINE_H

#include <stdint.h>

enum
{
    RAST_HIT_RESULT_ACCEPTED_FLAG = 0x8000,
    RAST_TARGET_HIT_COOLDOWN_INIT = 3,
    RAST_TARGET_HIT_COOLDOWN_UPDATES = 4,
    RAST_GENERIC_HIT_SPARK_TYPE = 0x08
};

typedef struct RastanAcceptedHit
{
    uint16_t accepted;
    uint16_t damage;
} RastanAcceptedHit;

/*
 * Decode the shipping $3FC1 result contract:
 *
 *   0                  -> no accepted player hit
 *   $8000 | damage     -> accepted player hit
 */
RastanAcceptedHit Rastan_DecodeAcceptedHit(uint16_t rawResult);

/*
 * Per-target suppression state at shipping DCB word $2F71,X.
 *
 * Negative values are hittable/inactive.
 * An accepted hit writes 3, then the global object update decrements:
 *
 *   3 -> 2 -> 1 -> 0 -> $FFFF
 *
 * so the target becomes hittable again after four of its update passes.
 */
int Rastan_TargetCanAcceptHit(int16_t hitCooldown);
int16_t Rastan_TargetAcceptedHitCooldown(void);
int16_t Rastan_TargetAdvanceHitCooldown(int16_t hitCooldown);

/* Saturating unsigned target-life subtraction used by reconstructed callers. */
uint16_t Rastan_ApplyPlayerDamage(uint16_t life, uint16_t damage);

/*
 * Round-boss incoming-damage multiplier after $3FC1 has accepted the hit.
 * DCB1/DCB2/DCB3 use x1; DCB4 uses ASL and therefore x2.
 */
uint16_t Rastan_BossIncomingDamage(unsigned bossOverlay, uint16_t damage);

#endif
