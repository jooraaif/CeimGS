/*
 CeimGS - Serpent dispatch interface

 Types and declarations for serpent dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SNAKE_SCHEDULER_H
#define RASTAN_SNAKE_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_snake_collision.h"
#include "rastan_snake_terrain_runtime.h"

typedef bool (*RastanSnakeCollisionInputFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *snake,
    RastanCollisionInput *input,
    void *user);

typedef void (*RastanSnakeCollisionResultFn)(
    RastanDcbIndex dcb,
    RastanSnakeCollisionPath path,
    const RastanDcbView *snake,
    const RastanSnakeCollisionOutcome *outcome,
    void *user);

typedef void (*RastanSnakeShapeFn)(
    RastanShapeId shape,
    int16_t x,
    int16_t y,
    void *user);

typedef void (*RastanSnakeKilledFn)(
    RastanDcbIndex dcb,
    uint16_t scoreUnits,
    void *user);

typedef void (*RastanSnakeOffscreenFn)(
    RastanDcbIndex dcb,
    void *user);

typedef struct RastanSnakeSchedulerContext
{
    const RastanTerrainProbeOps *terrainOps;
    const RastanTerrainMemory *terrainMemory;

    int16_t playerX;
    int16_t playerY;

    const struct RastanFireSwordSnapshotState *fireSwordSnapshotState;
    const RastanCollisionSharedState *collisionSharedState;

    RastanSnakeCollisionInputFn prepareCollisionInput;
    void *collisionInputUser;

    RastanSnakeCollisionResultFn consumeCollisionResult;
    void *collisionResultUser;

    RastanSnakeShapeFn submitShape;
    void *shapeUser;

    RastanSnakeKilledFn killed;
    void *killedUser;

    RastanSnakeOffscreenFn offscreen;
    void *offscreenUser;

    /* Resident $A276 consumes one RNG word on the ground/combat path. */
    uint16_t (*rng)(void *user);
    void *rngUser;

    /* $3498 precedes the death-only POSY adjustment. Optional split
     * score consumer; killed remains the post-adjustment notification. */
    RastanSnakeKilledFn awardScore;
    void *scoreUser;
    /* Optional host admission, never consulted during active attacks. */
    bool (*allowAttack)(RastanDcbIndex, const RastanDcbView*, void*);
    bool (*allowEarlyAttack)(RastanDcbIndex, const RastanDcbView*, void*);
    void *attackUser;
} RastanSnakeSchedulerContext;

typedef enum RastanSnakeScheduledResult
{
    RAST_SNAKE_SCHEDULED_UNSUPPORTED = 0,
    RAST_SNAKE_SCHEDULED_UPDATED,
    RAST_SNAKE_SCHEDULED_KILLED,
    RAST_SNAKE_SCHEDULED_OFFSCREEN
} RastanSnakeScheduledResult;

RastanSnakeScheduledResult Rastan_SnakeScheduledStep(
    RastanDcbIndex dcb,
    RastanSnakeSchedulerContext *context);

#endif
