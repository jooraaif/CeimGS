/*
 CeimGS - Medusa collision

 Native body and attack collision geometry and hit outcomes.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_medusa_collision.h"
#include <string.h>

const RastanCollisionBodyRecord g_rastanMedusaBodyTemplate =
    {0, 0, -2, +3, -15, +20, 8, 4};
const RastanCollisionBodyRecord g_rastanMedusaGasBodyTemplate =
    {0, 0, -3, +3, -7, +8, 0, 12};

RastanMedusaCollisionOutcome Rastan_MedusaEvaluateBodyCollision(
    RastanDcbView *medusa, int16_t playerX, int16_t playerY,
    RastanCollisionInput *input)
{
    RastanMedusaCollisionOutcome out;
    RastanCollisionBodyRecord body;
    memset(&out, 0, sizeof(out));
    if (medusa == 0 || input == 0 || medusa->type != RAST_MEDUSA_TYPE)
        return out;

    body = g_rastanMedusaBodyTemplate;
    body.originX = (uint16_t)medusa->x;
    body.originY = (uint16_t)medusa->y;
    input->targetType = medusa->type;
    input->targetTimer = medusa->timer;
    out.resultWord = Rastan_EvaluateCollision(
        &body, &g_rastanDisabledSecondaryCollision, input, &out.actions);
    out.hit = Rastan_MedusaApplyBodyHit(
        medusa, playerX, playerY, out.resultWord);
    return out;
}

RastanMedusaGasCollisionResult Rastan_MedusaGasEvaluateCollision(
    const RastanDcbView *gas, uint16_t playerWeaponSelector,
    RastanCollisionInput *input)
{
    RastanMedusaGasCollisionResult out;
    RastanCollisionBodyRecord body;
    memset(&out, 0, sizeof(out));
    if (gas == 0 || input == 0 || gas->type != RAST_MEDUSA_GAS_TYPE)
        return out;

    body = g_rastanMedusaGasBodyTemplate;
    body.originX = (uint16_t)gas->x;
    body.originY = (uint16_t)gas->y;
    input->targetType = gas->type;
    input->targetTimer = gas->timer;
    out.resultWord = Rastan_EvaluateCollision(
        &body, &g_rastanDisabledSecondaryCollision, input, &out.actions);
    out.disposition = Rastan_MedusaGasClassifyCollision(
        out.resultWord, playerWeaponSelector);
    return out;
}
