/*
 CeimGS - Climbing warrior collision interface

 Types and declarations for climbing warrior collision.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBB_COLLISION_H
#define RASTAN_DCBB_COLLISION_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_dcbb_weapon_compositor.h"
#include "../mechanics/rastan_collision_runtime.h"

enum
{
    RAST_DCBB_BODY_RECORD_ADDR = 0xFC9E,
    RAST_DCBB_LIFE = 6,
    RAST_DCBB_SCORE_UNITS = 4
};

extern const RastanCollisionBodyRecord
    g_rastanDcbbBodyTemplate;

typedef enum RastanDcbbHitOutcome
{
    RAST_DCBB_HIT_NONE = 0,
    RAST_DCBB_HIT_SURVIVED,
    RAST_DCBB_HIT_KILLED
} RastanDcbbHitOutcome;

typedef struct RastanDcbbCollisionOutcome
{
    uint16_t resultWord;
    RastanCollisionActions actions;
    RastanDcbbHitOutcome hit;
    RastanDcbbWeaponFrame weapon;
} RastanDcbbCollisionOutcome;

/*
 * Normal movement/body collision path `$F9C1`.
 * Shipping uses resident disabled secondary descriptor `$45A3`.
 */
RastanDcbbCollisionOutcome Rastan_DcbbEvaluateBodyCollision(
    RastanDcbView *fighter,
    RastanCollisionInput *input);

/*
 * Attack common path `$F670/$F750`.
 * `$FB2B` is executed first; its dynamic `$FCB0` record is passed as the
 * secondary descriptor even on jump frame 8, where `$FB2B` disables it by
 * overwriting only the first word with `$8000`.
 */
RastanDcbbCollisionOutcome Rastan_DcbbEvaluateAttackCollision(
    RastanDcbView *fighter,
    RastanCollisionInput *input);

#endif
