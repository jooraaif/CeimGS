/*
 CeimGS - Scheduled collision services interface

 Types and declarations for scheduled collision services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SCHEDULED_COLLISION_H
#define RASTAN_SCHEDULED_COLLISION_H

#include <stdbool.h>
#include <stdint.h>

#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_collision_runtime.h"
#include "rastan_dcb_view_event_gate.h"

typedef uint16_t (*RastanRuntimeRngFn)(void *user);

typedef bool (*RastanCollisionInputFn)(
    RastanDcbIndex dcb,
    RastanDcbType type,
    const RastanDcbView *target,
    RastanCollisionInput *input,
    void *user);

typedef void (*RastanCollisionResultFn)(
    RastanDcbIndex dcb,
    RastanDcbType type,
    uint16_t resultWord,
    const RastanCollisionActions *actions,
    void *user);

typedef void (*RastanScheduledShapeFn)(
    RastanShapeId shape,
    int16_t x,
    int16_t y,
    void *user);

typedef void (*RastanScheduledRockEventFn)(
    RastanDcbIndex dcb,
    void *user);

typedef struct RastanScheduledCollisionContext
{
    RastanRuntimeRngFn rng;
    void *rngUser;

    const struct RastanFireSwordSnapshotState *fireSwordSnapshotState;
    const RastanCollisionSharedState *collisionSharedState;

    RastanCollisionInputFn prepareCollisionInput;
    void *collisionInputUser;

    RastanCollisionResultFn consumeCollisionResult;
    void *collisionResultUser;

    RastanScheduledShapeFn submitShape;
    void *shapeUser;

    /* Pass148 semantic owner for resident $02:4575 and its proven SFX consumers. */
    const RastanDcbViewEventServices *viewEventServices;

    /* Compatibility fallback for older hosts when viewEventServices is absent. */
    RastanScheduledRockEventFn rockEvent;
    void *rockEventUser;
} RastanScheduledCollisionContext;

typedef enum RastanScheduledStepResult
{
    RAST_SCHEDULED_UNSUPPORTED = 0,
    RAST_SCHEDULED_UPDATED,
    RAST_SCHEDULED_UPDATED_COLLISION
} RastanScheduledStepResult;

/*
 * End-to-end scheduled execution for collision-complete resident hazards.
 *
 * Currently bound:
 *   $12 repeating scripted-rock emitter
 *   $14 scripted falling/bouncing rock
 *   $3C pulsing vertical flame
 *   $68 timed directional flame burst
 *   $76 six-update falling-ice emitter
 *   $78 falling icicle + shatter lifecycle
 */
RastanScheduledStepResult Rastan_ScheduledHazardStep(
    RastanDcbIndex dcb,
    RastanScheduledCollisionContext *context);

#endif
