/*
 CeimGS - Chimera collision

 Native contact and attack collision geometry.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_chimera_collision.h"

#include <string.h>

/* Shipping X-side record patched at $AD7E before $3FC1. */
const RastanCollisionBodyRecord g_rastanChimeraBodyTemplate = {
    0, 0,
    -7, +9,
    -5, +21,
    8, 4
};

/* Shipping X-side record patched at $AE2D before $3FC1. */
const RastanCollisionBodyRecord g_rastanChimeraFireballBodyTemplate = {
    0, 0,
    -3, +3,
    -7, +8,
    0, 12
};

RastanChimeraCollisionOutcome Rastan_ChimeraEvaluateBodyCollision(
    const RastanDcbView *chimera,
    RastanCollisionInput *input)
{
    RastanChimeraCollisionOutcome out;
    RastanCollisionBodyRecord body;

    memset(&out, 0, sizeof(out));
    if (chimera == 0 || input == 0 || chimera->type != RAST_CHIMERA_TYPE)
        return out;

    body = g_rastanChimeraBodyTemplate;
    body.originX = (uint16_t)chimera->x;
    body.originY = (uint16_t)chimera->y;

    input->targetType = chimera->type;
    input->targetTimer = chimera->timer;

    out.resultWord = Rastan_EvaluateCollision(
        &body,
        &g_rastanDisabledSecondaryCollision,
        input,
        &out.actions);

    /* $ADBA AND #$00FF / BNE $ADC0 -> reward 3, destruction. */
    if ((out.resultWord & RAST_COLLISION_DAMAGE_MASK) != 0u)
    {
        out.killed = true;
        out.scoreUnits = RAST_CHIMERA_REWARD_UNITS;
    }

    return out;
}

RastanChimeraFireballCollisionOutcome
Rastan_ChimeraFireballEvaluateCollision(
    const RastanDcbView *fireball,
    uint16_t playerXtra1,
    RastanCollisionInput *input)
{
    RastanChimeraFireballCollisionOutcome out;
    RastanCollisionBodyRecord body;

    memset(&out, 0, sizeof(out));
    if (fireball == 0 || input == 0
        || fireball->type != RAST_CHIMERA_FIREBALL_TYPE)
        return out;

    body = g_rastanChimeraFireballBodyTemplate;
    body.originX = (uint16_t)fireball->x;
    body.originY = (uint16_t)fireball->y;

    input->targetType = fireball->type;
    input->targetTimer = fireball->timer;

    out.resultWord = Rastan_EvaluateCollision(
        &body,
        &g_rastanDisabledSecondaryCollision,
        input,
        &out.actions);

    /*
     * $AE42 ASL: carry = original bit 15.
     * If set, slot-zero XTRA1 is compared against 3; equality converts.
     * $AE52 ASL / BMI then tests original bit 13 ($2000 body overlap).
     */
    if ((out.resultWord & RAST_COLLISION_BODY_OVERLAP) != 0u)
        out.convertToImpact = true;
    else if ((out.resultWord & RAST_COLLISION_PLAYER_ATTACK_HIT) != 0u
             && playerXtra1 == 3u)
        out.convertToImpact = true;

    return out;
}
