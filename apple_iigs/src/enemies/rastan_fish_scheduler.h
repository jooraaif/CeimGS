/*
 CeimGS - Fish dispatch interface

 Types and declarations for fish dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_FISH_SCHEDULER_H
#define RASTAN_FISH_SCHEDULER_H

#include <stdint.h>

#include "../mechanics/rastan_collision_runtime.h"
#include "rastan_resident_fish_runtime.h"

typedef enum RastanFishScheduledResult
{
    RAST_FISH_SCHEDULED_UNSUPPORTED = 0,
    RAST_FISH_SCHEDULED_UPDATED,
    RAST_FISH_SCHEDULED_KILLED
} RastanFishScheduledResult;

typedef void (*RastanFishPrepareCollisionFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *fish,
    RastanCollisionInput *input,
    void *user);

typedef void (*RastanFishConsumeCollisionFn)(
    RastanDcbIndex dcb,
    RastanDcbView *fish,
    uint16_t resultWord,
    const RastanCollisionActions *actions,
    void *user);

typedef void (*RastanFishSubmitPoseFn)(
    RastanDcbIndex dcb,
    const RastanFishPose *pose,
    const RastanDcbView *fish,
    void *user);

typedef void (*RastanFishAwardScoreFn)(
    RastanDcbIndex dcb,
    uint16_t scoreUnits,
    void *user);

typedef void (*RastanFishDestroyFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *fish,
    void *user);

typedef struct RastanFishSchedulerContext
{
    RastanFishPrepareCollisionFn prepareCollisionInput;
    void *collisionInputUser;

    RastanFishConsumeCollisionFn consumeCollisionResult;
    void *collisionResultUser;

    RastanFishSubmitPoseFn submitPose;
    void *poseUser;

    RastanFishAwardScoreFn awardScore;
    void *scoreUser;

    /* External boundary for common no-random-drop destruction service $39E9. */
    RastanFishDestroyFn destroy;
    void *destroyUser;
} RastanFishSchedulerContext;

/* Exact X-side record at shipping $03:7698, patched from the temporary pose. */
RastanCollisionBodyRecord Rastan_FishBuildCollisionBody(
    const RastanFishPose *pose);

RastanFishScheduledResult Rastan_FishScheduledStep(
    RastanDcbIndex dcb,
    RastanFishSchedulerContext *ctx);

#endif
