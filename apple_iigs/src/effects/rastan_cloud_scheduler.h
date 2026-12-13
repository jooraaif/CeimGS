/*
 CeimGS - Cloud effect dispatch interface

 Types and declarations for cloud effect dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CLOUD_SCHEDULER_H
#define RASTAN_CLOUD_SCHEDULER_H

#include <stdint.h>
#include "../audio/rastan_audio_services.h"

#include "../mechanics/rastan_collision_runtime.h"
#include "rastan_cloud_runtime.h"

typedef enum RastanCloudScheduledResult
{
    RAST_CLOUD_SCHEDULED_UNSUPPORTED = 0,
    RAST_CLOUD_SCHEDULED_UPDATED
} RastanCloudScheduledResult;

typedef uint16_t (*RastanCloudRngFn)(void *user);

typedef void (*RastanCloudPrepareCollisionFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *cloud,
    RastanCollisionInput *input,
    void *user);

typedef void (*RastanCloudConsumeCollisionFn)(
    RastanDcbIndex dcb,
    RastanDcbView *cloud,
    uint16_t resultWord,
    const RastanCollisionActions *actions,
    void *user);

typedef void (*RastanCloudSubmitDrawFn)(
    RastanDcbIndex dcb,
    const RastanCloudDrawList *draw,
    void *user);

typedef void (*RastanCloudRawTransitionFn)(
    RastanDcbIndex dcb,
    uint16_t a,
    uint16_t x,
    uint16_t y,
    void *user);

typedef struct RastanCloudSchedulerContext
{
    int16_t scrollX;
    int16_t scrollY;

    RastanCloudRngFn rng;
    void *rngUser;

    /* Required for complete support because Action1 $06 always calls $3FC1. */
    RastanCloudPrepareCollisionFn prepareCollisionInput;
    void *collisionInputUser;

    RastanCloudConsumeCollisionFn consumeCollisionResult;
    void *collisionResultUser;

    RastanCloudSubmitDrawFn submitDraw;
    void *drawUser;

    const RastanAudioServices *audioServices;

    /* Historical ABI only; Pass185 never selects this raw audio callback. */
    /* Exact $7A3D service call: A=$105C, X=$FFFF, Y=$FF04, JSL $03:0087. */
    RastanCloudRawTransitionFn rawTransitionService;
    void *rawTransitionUser;
} RastanCloudSchedulerContext;

/* Exact X-side record at $7AD3, using the pre-increment Action1-$06 STEP1. */
RastanCollisionBodyRecord Rastan_CloudBuildCollisionBody(
    const RastanDcbView *cloud,
    uint16_t oldStep1);

RastanCloudScheduledResult Rastan_CloudScheduledStep(
    RastanDcbIndex dcb,
    RastanCloudSchedulerContext *ctx);

#endif
