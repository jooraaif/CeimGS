/*
 CeimGS - Fire Sword projectile runtime

 Reconstruct native projectile motion and state updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_fire_sword_projectile_runtime.h"

int Rastan_FireSwordMotionForDirection(
    uint16_t direction,
    RastanFireSwordMotion *out)
{
    RastanFireSwordMotion v;

    switch (direction)
    {
    case RAST_FIRE_SWORD_LEFT:
        v.dx = -8; v.dy = 0;
        v.probeDirection = RAST_FIRE_SWORD_LEFT;
        break;
    case RAST_FIRE_SWORD_RIGHT:
        v.dx = 8; v.dy = 0;
        v.probeDirection = RAST_FIRE_SWORD_RIGHT;
        break;
    case RAST_FIRE_SWORD_UP:
        v.dx = 0; v.dy = -14;
        v.probeDirection = RAST_FIRE_SWORD_UP;
        break;
    case RAST_FIRE_SWORD_DOWN:
        v.dx = 0; v.dy = 14;
        v.probeDirection = RAST_FIRE_SWORD_DOWN;
        break;
    default:
        return 0;
    }

    if (out != 0)
        *out = v;
    return 1;
}

uint16_t Rastan_FireSwordNextAnimationStep(uint16_t step)
{
    step = (uint16_t)(step + 2u);
    if (step >= 8u)
        step = 0u;
    return step;
}

int Rastan_FireSwordShapeForAnimationStep(
    uint16_t step,
    uint16_t *shapeOut)
{
    uint16_t shape;

    if ((step & 1u) != 0u || step >= 8u)
        return 0;
    shape = g_rastanFireSwordShapes[step >> 1];
    if (shapeOut != 0)
        *shapeOut = shape;
    return 1;
}

int Rastan_FireSwordAdvanceLifetime(
    uint16_t oldTicks,
    uint16_t *newTicks)
{
    uint16_t next = (uint16_t)(oldTicks + 1u);
    if (newTicks != 0)
        *newTicks = next;
    return next >= RAST_FIRE_SWORD_LIFETIME_TICKS;
}

RastanFireSwordImpactTransition Rastan_FireSwordImpactTransition(void)
{
    RastanFireSwordImpactTransition t;
    t.type = 0x24u;
    t.effectStep = 0u;
    return t;
}
