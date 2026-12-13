/*
 CeimGS - Fire Sword projectile runtime interface

 Types and declarations for fire sword projectile runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_FIRE_SWORD_PROJECTILE_RUNTIME_H
#define RASTAN_FIRE_SWORD_PROJECTILE_RUNTIME_H

#include <stdint.h>
#include "rastan_projectiles.h"

typedef struct RastanFireSwordMotion
{
    int16_t dx;
    int16_t dy;
    RastanFireSwordDirection probeDirection;
} RastanFireSwordMotion;

typedef struct RastanFireSwordImpactTransition
{
    uint16_t type;
    uint16_t effectStep;
} RastanFireSwordImpactTransition;

/*
 * Proven controller-local contract from shipping $02:8A74.
 * This layer deliberately does not choose the cross-subsystem update order.
 */
int Rastan_FireSwordMotionForDirection(
    uint16_t direction,
    RastanFireSwordMotion *out);

/* STEP is an even four-slot cursor: 0,2,4,6 -> wrap to 0. */
uint16_t Rastan_FireSwordNextAnimationStep(uint16_t step);

/* Shape selected by an already-established even cursor value. */
int Rastan_FireSwordShapeForAnimationStep(
    uint16_t step,
    uint16_t *shapeOut);

/*
 * Advance shipping XTRA4 by one update.
 * Retail frees when the post-increment unsigned value is >= 20. This covers
 * the normal 19 -> 20 lifetime edge and collision-forced hit state $0028.
 */
int Rastan_FireSwordAdvanceLifetime(
    uint16_t oldTicks,
    uint16_t *newTicks);

/* Exact same-slot type-$24 rewrite target used only by terrain blockage. */
RastanFireSwordImpactTransition Rastan_FireSwordImpactTransition(void);

#endif
