/*
 CeimGS - Mantis dispatch interface

 Types and declarations for mantis dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_MANY_ARMED_BUG_SCHEDULER_H
#define RASTAN_MANY_ARMED_BUG_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>
#include "rastan_many_armed_bug_runtime.h"
#include "rastan_many_armed_bug_collision.h"
#include "../mechanics/rastan_resident_ground_terrain.h"
#include "../effects/rastan_impact_runtime.h"
#include "../mechanics/rastan_dcb_view_event_gate.h"

typedef uint16_t (*RastanBugRngFn)(void *user);

typedef bool (*RastanBugCollisionInputFn)(
    RastanDcbIndex dcb, const RastanDcbView *actor,
    RastanCollisionInput *input, void *user);

typedef void (*RastanBugCollisionResultFn)(
    RastanDcbIndex dcb, const RastanDcbView *actor, uint16_t resultWord,
    const RastanCollisionActions *actions, void *user);

typedef void (*RastanBugKilledFn)(
    RastanDcbIndex dcb, uint16_t scoreUnits, void *user);

typedef void (*RastanBugOffscreenFn)(RastanDcbIndex dcb, void *user);

typedef void (*RastanBugProjectileSpawnedFn)(
    RastanDcbIndex parent, RastanDcbIndex child,
    const RastanBugProjectileSpawn *spawn, void *user);

typedef void (*RastanBugShapeFn)(
    RastanDcbIndex dcb, RastanShapeId shape, int16_t x, int16_t y, void *user);

typedef void (*RastanBugImpactFirstFrameFn)(
    RastanDcbIndex dcb, void *user);

typedef struct RastanManyArmedBugSchedulerContext
{
    RastanShapeId bodyShape; /* current $B80D publication, consumed by renderer */
    const RastanTerrainProbeOps *terrainOps;
    const RastanTerrainMemory *terrainMemory;
    int16_t playerX, playerY;

    RastanBugRngFn rng;
    void *rngUser;

    const struct RastanFireSwordSnapshotState *fireSwordSnapshotState;
    const RastanCollisionSharedState *collisionSharedState;

    RastanBugCollisionInputFn prepareCollisionInput;
    void *collisionInputUser;
    RastanBugCollisionResultFn consumeCollisionResult;
    void *collisionResultUser;

    RastanBugKilledFn killed;
    void *killedUser;
    RastanBugOffscreenFn offscreen;
    void *offscreenUser;

    RastanBugProjectileSpawnedFn projectileSpawned;
    void *projectileSpawnedUser;

    RastanBugShapeFn submitShape;
    void *shapeUser;
    const RastanDcbViewEventServices *viewEventServices;
    /* Historical ABI only; Pass315 never selects this impact callback. */
    RastanBugImpactFirstFrameFn impactFirstFrame;
    void *impactUser;
    /* Optional host policy after the native range gate and single RNG draw.
     * NULL selects the original decision. Active volleys never call it. */
    bool (*chooseAttack)(RastanDcbIndex, const RastanDcbView*, uint16_t, void*);
    void *attackUser;
} RastanManyArmedBugSchedulerContext;

typedef enum RastanManyArmedBugStepResult
{
    RAST_BUG_STEP_UNSUPPORTED = 0,
    RAST_BUG_STEP_UPDATED,
    RAST_BUG_STEP_KILLED,
    RAST_BUG_STEP_OFFSCREEN
} RastanManyArmedBugStepResult;

typedef enum RastanBugProjectileStepResult
{
    RAST_BUG_PROJECTILE_UNSUPPORTED = 0,
    RAST_BUG_PROJECTILE_UPDATED,
    RAST_BUG_PROJECTILE_IMPACT
} RastanBugProjectileStepResult;

RastanManyArmedBugStepResult Rastan_ManyArmedBugScheduledStep(
    RastanDcbIndex dcb, RastanManyArmedBugSchedulerContext *context);

RastanBugProjectileStepResult Rastan_BugProjectileScheduledStep(
    RastanDcbIndex dcb, RastanManyArmedBugSchedulerContext *context);

#endif

