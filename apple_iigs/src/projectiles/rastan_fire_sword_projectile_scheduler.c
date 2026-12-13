/*
 CeimGS - Fire Sword projectile dispatch

 Coordinate projectile updates, collision and rendering services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_fire_sword_projectile_scheduler.h"

RastanTerrainProbeSetup Rastan_FireSwordBuildTerrainProbe(
    const RastanDcbView *projectile)
{
    RastanTerrainProbeSetup setup = {0, 0, -1, -1, -1, 1};

    if (projectile != 0)
    {
        setup.anchorX = projectile->x;
        setup.anchorY = projectile->y;
    }
    return setup;
}

static void rewrite_as_impact(RastanDcbIndex dcb, RastanDcbView *projectile)
{
    RastanFireSwordImpactTransition impact =
        Rastan_FireSwordImpactTransition();

    projectile->type = impact.type;
    projectile->step1 = impact.effectStep;
    Rastan_DcbWrite(dcb, projectile);
}

RastanFireSwordScheduledResult Rastan_FireSwordScheduledStep(
    RastanDcbIndex dcb,
    RastanFireSwordSchedulerContext *ctx)
{
    RastanDcbView projectile;
    RastanTerrainProbeSetup setup;
    RastanTerrain368CResult surface;
    uint16_t oldStep;
    uint16_t shape;
    uint16_t newLifetime;
    uint16_t direction;
    int16_t verticalDelta;
    int blocked;

    if (ctx == 0 || ctx->terrain.readWord24 == 0)
        return RAST_FIRE_SWORD_SCHEDULED_UNSUPPORTED;

    projectile = Rastan_DcbRead(dcb);
    if (projectile.type != RAST_DCB_FIRE_SWORD_PROJECTILE)
        return RAST_FIRE_SWORD_SCHEDULED_UNSUPPORTED;

    oldStep = projectile.step1;
    if (!Rastan_FireSwordShapeForAnimationStep(oldStep, &shape))
        return RAST_FIRE_SWORD_SCHEDULED_UNSUPPORTED;

    /* Shipping stores the advanced animation STEP before lifetime handling. */
    projectile.step1 = Rastan_FireSwordNextAnimationStep(oldStep);

    /*
     * XTRA4 is the shipping lifetime/termination field at $3151,X.
     * Normal frames count upward; $02:3FC1 can force $0028 after an enemy hit.
     * Retail increments first and frees on any resulting value >= 20.
     */
    if (Rastan_FireSwordAdvanceLifetime(projectile.xtra4, &newLifetime))
    {
        projectile.xtra4 = newLifetime;
        Rastan_DcbWrite(dcb, &projectile);
        Rastan_DcbFree(dcb);
        Rastan_DcbRawCounter6CDecrement();
        return RAST_FIRE_SWORD_SCHEDULED_EXPIRED;
    }
    projectile.xtra4 = newLifetime;
    Rastan_DcbWrite(dcb, &projectile);

    /* $34F1 sees the pre-movement coordinates and the OLD STEP-selected shape. */
    if (ctx->submitShape != 0)
    {
        ctx->submitShape(
            dcb, shape, projectile.x, projectile.y, &projectile, ctx->shapeUser);
    }

    setup = Rastan_FireSwordBuildTerrainProbe(&projectile);
    direction = projectile.xtra2;
    blocked = 0;

    switch (direction)
    {
    case RAST_FIRE_SWORD_LEFT:
        blocked = Rastan_TerrainPrimitive3750WithX(
            &setup, 0, -1, &ctx->terrain) == 0u;
        if (!blocked)
            projectile.x = (int16_t)((uint16_t)projectile.x - 8u);
        break;

    case RAST_FIRE_SWORD_RIGHT:
        blocked = Rastan_TerrainPrimitive36F9WithX(
            &setup, 0, 1, &ctx->terrain) == 0u;
        if (!blocked)
            projectile.x = (int16_t)((uint16_t)projectile.x + 8u);
        break;

    case RAST_FIRE_SWORD_UP:
        verticalDelta = Rastan_TerrainProbe37B1(
            &setup, -14, &ctx->terrain);
        blocked = verticalDelta == 0;
        if (!blocked)
        {
            projectile.y = (int16_t)(
                (uint16_t)projectile.y + (uint16_t)verticalDelta);
        }
        break;

    case RAST_FIRE_SWORD_DOWN:
        surface = Rastan_TerrainPrimitive368C(
            &setup, 0, 0, &ctx->terrain);
        blocked = surface.carrySet ? 1 : 0;
        if (!blocked)
            projectile.y = (int16_t)((uint16_t)projectile.y + 14u);
        break;

    default:
        return RAST_FIRE_SWORD_SCHEDULED_UNSUPPORTED;
    }

    if (blocked)
    {
        rewrite_as_impact(dcb, &projectile);
        return RAST_FIRE_SWORD_SCHEDULED_IMPACT;
    }

    Rastan_DcbWrite(dcb, &projectile);
    return RAST_FIRE_SWORD_SCHEDULED_MOVED;
}
