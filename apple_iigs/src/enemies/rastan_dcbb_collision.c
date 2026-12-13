/*
 CeimGS - Climbing warrior collision

 Native body and weapon collision records.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbb_collision.h"

#include <string.h>

const RastanCollisionBodyRecord
g_rastanDcbbBodyTemplate = {
    0,0, -3,+3, -15,+25, 0,4
};

static RastanDcbbHitOutcome apply_hit(
    RastanDcbView *fighter,
    uint16_t resultWord)
{
    uint16_t damage = resultWord & 0x00FFu;

    if (damage == 0u)
        return RAST_DCBB_HIT_NONE;

    if (damage >= fighter->life)
    {
        fighter->life = (uint16_t)(fighter->life - damage);
        return RAST_DCBB_HIT_KILLED;
    }

    fighter->life = (uint16_t)(fighter->life - damage);
    return RAST_DCBB_HIT_SURVIVED;
}

static RastanDcbbCollisionOutcome evaluate(
    RastanDcbView *fighter,
    const RastanCollisionSecondaryRecord *secondary,
    RastanDcbbWeaponFrame weapon,
    RastanCollisionInput *input)
{
    RastanDcbbCollisionOutcome out;
    RastanCollisionBodyRecord body;

    memset(&out, 0, sizeof(out));
    out.weapon = weapon;

    if (fighter == 0 || input == 0 || fighter->type != 0x2Au)
        return out;

    body = g_rastanDcbbBodyTemplate;
    body.originX = (uint16_t)fighter->x;
    body.originY = (uint16_t)fighter->y;
    body.channel0CDamage =
        (fighter->xtra2 == 2u) ? 12u :
        (fighter->xtra2 == 0u || fighter->xtra2 == 4u) ? 8u : 0u;

    input->targetType = fighter->type;
    input->targetTimer = fighter->timer;

    out.resultWord = Rastan_EvaluateCollision(
        &body, secondary, input, &out.actions);
    out.hit = apply_hit(fighter, out.resultWord);
    return out;
}

RastanDcbbCollisionOutcome Rastan_DcbbEvaluateBodyCollision(
    RastanDcbView *fighter,
    RastanCollisionInput *input)
{
    RastanDcbbWeaponFrame empty;
    memset(&empty, 0, sizeof(empty));
    return evaluate(
        fighter,
        &g_rastanDisabledSecondaryCollision,
        empty,
        input);
}

RastanDcbbCollisionOutcome Rastan_DcbbEvaluateAttackCollision(
    RastanDcbView *fighter,
    RastanCollisionInput *input)
{
    RastanDcbbWeaponFrame weapon =
        Rastan_DcbbComposeWeaponFrame(fighter);

    if (!weapon.validVariant)
    {
        RastanDcbbCollisionOutcome out;
        memset(&out, 0, sizeof(out));
        return out;
    }

    return evaluate(fighter, &weapon.secondary, weapon, input);
}
