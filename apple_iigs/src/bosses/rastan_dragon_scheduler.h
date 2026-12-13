/*
 CeimGS - Dragon boss dispatch interface

 Types and declarations for dragon boss dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DRAGON_SCHEDULER_H
#define RASTAN_DRAGON_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>
#include "rastan_dragon_runtime.h"
#include "rastan_dragon_subordinates.h"

typedef enum RastanDragonCollisionKind
{
    RAST_DRAGON_COLLISION_PRIMARY = 0,
    RAST_DRAGON_COLLISION_SELECTOR
} RastanDragonCollisionKind;

typedef uint16_t (*RastanDragonRngFn)(void *user);
typedef bool (*RastanDragonRenderFn)(
    RastanDcbIndex dcb, uint16_t drawQueueSelector,
    const RastanDragonPrivate *dragon, void *user);
typedef uint16_t (*RastanDragonCollisionFn)(
    RastanDcbIndex dcb, RastanDragonCollisionKind kind,
    const RastanDragonPrivate *dragon, void *user);
typedef void (*RastanDragonEffectFn)(RastanDcbIndex dcb, void *user);
typedef void (*RastanDragonScoreFn)(uint16_t scoreUnits, void *user);
typedef void (*RastanDragonTraceFn)(uint16_t overlayAddress, void *user);

typedef struct RastanDragonSchedulerContext
{
    RastanDragonPrivate *dragon;
    RastanDragonDeathRuntime *death;

    /* Overlay-private $EF16/$EF14 sequence state used by $EECF. */
    uint16_t eecfCursor;
    uint16_t eecfRemaining;

    RastanDcbIndex fireDcb;
    RastanDcbIndex deathDcb;

    RastanDragonRngFn rngNext;
    void *rngUser;
    RastanDragonRenderFn render;
    void *renderUser;
    RastanDragonCollisionFn collision;
    void *collisionUser;
    RastanDragonEffectFn startFireEffect;
    void *startFireEffectUser;
    RastanDragonEffectFn hitEffect;
    void *hitEffectUser;
    RastanDragonScoreFn score;
    void *scoreUser;
    RastanDragonTraceFn trace;
    void *traceUser;
} RastanDragonSchedulerContext;

typedef enum RastanDragonScheduledStatus
{
    RAST_DRAGON_SCHEDULED_UNSUPPORTED = 0,
    RAST_DRAGON_SCHEDULED_UPDATED,
    RAST_DRAGON_SCHEDULED_KILLED,
    RAST_DRAGON_SCHEDULED_DRAW_ERROR,
    RAST_DRAGON_SCHEDULED_ALLOC_ERROR,
    RAST_DRAGON_SCHEDULED_INVALID_STATE
} RastanDragonScheduledStatus;

typedef struct RastanDragonScheduledResult
{
    RastanDragonScheduledStatus status;
    uint16_t collisionCalls;
    RastanDcbIndex spawnedFireDcb;
    RastanDcbIndex spawnedDeathDcb;
} RastanDragonScheduledResult;

RastanDragonScheduledResult Rastan_DragonMasterScheduledStep(
    RastanDcbIndex dcb, uint16_t drawQueueSelector,
    RastanDragonSchedulerContext *ctx);

#endif
