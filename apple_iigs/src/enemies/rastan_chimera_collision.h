/*
 CeimGS - Chimera collision interface

 Types and declarations for chimera collision.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CHIMERA_COLLISION_H
#define RASTAN_CHIMERA_COLLISION_H

#include <stdbool.h>
#include <stdint.h>

#include "../dcb/rastan_dcb_runtime.h"
#include "../mechanics/rastan_collision_runtime.h"
#include "rastan_chimera_kemmler.h"

enum
{
    RAST_CHIMERA_BODY_RECORD_ADDR    = 0xB049,
    RAST_FIREBALL_BODY_RECORD_ADDR   = 0xB037,
    RAST_CHIMERA_REWARD_UNITS        = 3
};

extern const RastanCollisionBodyRecord g_rastanChimeraBodyTemplate;
extern const RastanCollisionBodyRecord g_rastanChimeraFireballBodyTemplate;

typedef struct RastanChimeraCollisionOutcome
{
    uint16_t resultWord;
    RastanCollisionActions actions;
    bool killed;
    uint16_t scoreUnits;
} RastanChimeraCollisionOutcome;

typedef struct RastanChimeraFireballCollisionOutcome
{
    uint16_t resultWord;
    RastanCollisionActions actions;
    bool convertToImpact;
} RastanChimeraFireballCollisionOutcome;

RastanChimeraCollisionOutcome Rastan_ChimeraEvaluateBodyCollision(
    const RastanDcbView *chimera,
    RastanCollisionInput *input);

/*
 * Exact $AE2D collision conversion decision.
 *
 * Shipping converts a fireball to type $24 when:
 *   - $3FC1 reports primary body/player overlap ($2000), OR
 *   - $3FC1 reports a player-attack hit ($8000) while slot-zero XTRA1 == 3.
 *
 * The raw player-slot lane is intentionally kept as `playerXtra1` because its
 * higher-level meaning is not required to reproduce this caller.
 */
RastanChimeraFireballCollisionOutcome
Rastan_ChimeraFireballEvaluateCollision(
    const RastanDcbView *fireball,
    uint16_t playerXtra1,
    RastanCollisionInput *input);

#endif
