/*
 CeimGS - Weapon pickup dispatch

 Coordinate weapon pickup updates and collision services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_weapon_pickup_scheduler.h"

#include <string.h>

static uint16_t raw_service_y_for_type(uint16_t dcbType)
{
    return dcbType == RAST_BATTLE_AXE_PICKUP_TYPE
        ? 0xFF00u
        : 0xC000u;
}

RastanCollisionBodyRecord Rastan_WeaponPickupBuildCollisionBody(
    const RastanDcbView *pickup)
{
    RastanCollisionBodyRecord body = {
        0, 0,
        -4, 1,
        0, 8,
        0, 0
    };

    if (pickup != 0)
    {
        body.originX = (uint16_t)pickup->x;
        body.originY = (uint16_t)pickup->y;
    }
    return body;
}

/* Original $629A/$634D/$6403 BIT #$0100 / BNE dispatcher tail
 * rejects projectile hits after the shared collision service. Only a
 * nonzero low byte without that bit collects. T.13h.1a restores D18. */
int Rastan_WeaponPickupAcceptsCollision(uint16_t resultWord)
{
    return (resultWord & RAST_COLLISION_FIRE_PROJECTILE_HIT) == 0u
        && (resultWord & RAST_COLLISION_DAMAGE_MASK) != 0u;
}

int Rastan_WeaponPickupFrameAndAdvance(
    uint16_t dcbType,
    uint16_t oldStep1,
    uint16_t *shapeOut,
    uint16_t *newStep1Out)
{
    const uint16_t *table;
    uint16_t shape;
    uint16_t next;

    switch (dcbType)
    {
    case RAST_BATTLE_AXE_PICKUP_TYPE:
        if ((oldStep1 & 1u) != 0u || oldStep1 > 6u)
            return 0;
        table = g_rastanBattleAxePickupShapes;
        shape = table[oldStep1 >> 1];
        next = (uint16_t)((oldStep1 + 2u) & 7u);
        break;

    case RAST_MACE_PICKUP_TYPE:
        if ((oldStep1 & 1u) != 0u || oldStep1 > 6u)
            return 0;
        table = g_rastanMacePickupShapes;
        shape = table[oldStep1 >> 1];
        next = (uint16_t)((oldStep1 + 2u) & 7u);
        break;

    case RAST_FIRE_SWORD_PICKUP_TYPE:
        if ((oldStep1 & 1u) != 0u || oldStep1 > 4u)
            return 0;
        table = g_rastanFireSwordPickupShapes;
        shape = table[oldStep1 >> 1];
        next = (uint16_t)(oldStep1 + 2u);
        if (next == 6u)
            next = 0u;
        break;

    default:
        return 0;
    }

    if (shapeOut != 0)
        *shapeOut = shape;
    if (newStep1Out != 0)
        *newStep1Out = next;
    return 1;
}

static void run_persistent_cleanup(
    const RastanDcbView *pickup,
    uint16_t dcbType,
    RastanWeaponPickupSchedulerContext *ctx)
{
    uint16_t refs[4];
    unsigned i;

    if (ctx->persistentOr45F1 == 0 || pickup == 0)
        return;

    /* Axe alone has BMI immediately after LDY XTRA2. */
    if (dcbType == RAST_BATTLE_AXE_PICKUP_TYPE
        && (int16_t)pickup->xtra2 < 0)
        return;

    if (dcbType != RAST_BATTLE_AXE_PICKUP_TYPE
        && dcbType != RAST_MACE_PICKUP_TYPE)
        return;

    refs[0] = pickup->xtra2;
    refs[1] = pickup->xtra3;
    refs[2] = pickup->xtra4;
    refs[3] = pickup->xtra5;

    for (i = 0; i < 4u; ++i)
        ctx->persistentOr45F1(refs[i], pickup->xtra1, ctx->persistentUser);
}

RastanWeaponPickupScheduledResult Rastan_WeaponPickupScheduledStep(
    RastanDcbIndex dcb,
    RastanWeaponPickupSchedulerContext *ctx)
{
    RastanDcbView pickup;
    RastanCollisionBodyRecord body;
    RastanCollisionInput input;
    RastanCollisionActions actions;
    RastanWeaponPickupResult plan;
    uint16_t oldStep;
    uint16_t shape;
    uint16_t newStep;
    uint16_t resultWord;

    if (ctx == 0 || ctx->prepareCollisionInput == 0)
        return RAST_WEAPON_PICKUP_SCHEDULED_UNSUPPORTED;

    pickup = Rastan_DcbRead(dcb);
    if (pickup.type != RAST_BATTLE_AXE_PICKUP_TYPE
        && pickup.type != RAST_MACE_PICKUP_TYPE
        && pickup.type != RAST_FIRE_SWORD_PICKUP_TYPE)
        return RAST_WEAPON_PICKUP_SCHEDULED_UNSUPPORTED;

    oldStep = pickup.step1;
    if (!Rastan_WeaponPickupFrameAndAdvance(
            pickup.type, oldStep, &shape, &newStep))
        return RAST_WEAPON_PICKUP_SCHEDULED_UNSUPPORTED;

    /* Shipping stores the advanced STEP before $34F1 and $3FC1. */
    pickup.step1 = newStep;
    Rastan_DcbWrite(dcb, &pickup);

    if (ctx->submitShape != 0)
    {
        ctx->submitShape(
            dcb, shape, pickup.x, pickup.y, &pickup, ctx->shapeUser);
    }

    memset(&input, 0, sizeof(input));
    ctx->prepareCollisionInput(dcb, &pickup, &input, ctx->collisionInputUser);
    input.targetType = pickup.type;
    input.targetTimer = pickup.timer;

    body = Rastan_WeaponPickupBuildCollisionBody(&pickup);
    resultWord = Rastan_EvaluateCollision(
        &body,
        &g_rastanDisabledSecondaryCollision,
        &input,
        &actions);

    Rastan_CollisionImportTargetWrites(dcb, &pickup, &actions);

    if (ctx->consumeCollisionResult != 0)
    {
        ctx->consumeCollisionResult(
            dcb, &pickup, resultWord, &actions, ctx->collisionResultUser);
    }

    if (!Rastan_WeaponPickupAcceptsCollision(resultWord))
    {
        Rastan_DcbWrite(dcb, &pickup);
        return RAST_WEAPON_PICKUP_SCHEDULED_UPDATED;
    }

    if (!Rastan_WeaponPickupPlan(pickup.type, ctx->currentScore, &plan))
        return RAST_WEAPON_PICKUP_SCHEDULED_UNSUPPORTED;

    /* Exact accepted-hit tail order from $626A/$631D/$63CE. */
    if (ctx->setWeaponSelector != 0)
        ctx->setWeaponSelector(plan.weaponSelector, ctx->weaponSelectorUser);
    if (ctx->setSpecialWeaponDuration != 0)
    {
        ctx->setSpecialWeaponDuration(
            plan.durationTicks, ctx->durationUser);
    }
    (void)Rastan_AudioSubmitSampled(
        ctx->audioServices, dcb, 0x1091u, 0xFFFFu,
        raw_service_y_for_type(pickup.type));
    if (ctx->awardScore != 0)
        ctx->awardScore(plan.scoreAward, ctx->scoreUser);

    Rastan_DcbFree(dcb);
    Rastan_DcbRawCounter6CDecrement();

    if (pickup.type == RAST_FIRE_SWORD_PICKUP_TYPE)
    {
        if (ctx->setFireSwordPackedState != 0)
        {
            ctx->setFireSwordPackedState(
                RAST_FIRE_SWORD_PACKED_STATE_INIT,
                ctx->fireSwordPackedStateUser);
        }
    }
    else
    {
        run_persistent_cleanup(&pickup, pickup.type, ctx);
    }

    return RAST_WEAPON_PICKUP_SCHEDULED_COLLECTED;
}
