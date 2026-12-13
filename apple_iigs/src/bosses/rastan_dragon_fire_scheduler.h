/*
 CeimGS - Dragon fire dispatch interface

 Types and declarations for dragon fire dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DRAGON_FIRE_SCHEDULER_H
#define RASTAN_DRAGON_FIRE_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>
#include "rastan_dragon_subordinates.h"

typedef bool (*RastanDragonFireRenderPieceFn)(
    RastanDcbIndex dcb,
    uint16_t drawQueueSelector,
    uint16_t descriptorAddress,
    uint16_t pieceIndex,
    uint16_t shape,
    int16_t x,
    int16_t y,
    void *user);

typedef uint16_t (*RastanDragonFireCollisionFn)(
    RastanDcbIndex dcb,
    const RastanDragonFireCollisionWork *work,
    void *user);

typedef void (*RastanDragonFireFrameTailFn)(void *user);
typedef void (*RastanDragonFireTraceFn)(uint16_t overlayAddress, void *user);

typedef struct RastanDragonFireSchedulerContext
{
    RastanDragonPrivate *dragon;

    RastanDragonFireRenderPieceFn renderPiece;
    void *renderPieceUser;
    RastanDragonFireCollisionFn collision;
    void *collisionUser;
    RastanDragonFireFrameTailFn frameTail;
    void *frameTailUser;
    RastanDragonFireTraceFn trace;
    void *traceUser;
} RastanDragonFireSchedulerContext;

typedef enum RastanDragonFireScheduledStatus
{
    RAST_DRAGON_FIRE_SCHEDULED_UNSUPPORTED = 0,
    RAST_DRAGON_FIRE_SCHEDULED_UPDATED,
    RAST_DRAGON_FIRE_SCHEDULED_FINISHED,
    RAST_DRAGON_FIRE_SCHEDULED_DRAW_ERROR,
    RAST_DRAGON_FIRE_SCHEDULED_INVALID_STATE
} RastanDragonFireScheduledStatus;

typedef struct RastanDragonFireScheduledResult
{
    RastanDragonFireScheduledStatus status;
    RastanDragonFireUpdate fireUpdate;
    uint16_t renderPieceCount;
    uint16_t collisionCalls;
} RastanDragonFireScheduledResult;

RastanDragonFireScheduledResult Rastan_DragonFireScheduledStep(
    RastanDcbIndex dcb,
    uint16_t drawQueueSelector,
    RastanDragonFireSchedulerContext *ctx);

#endif
