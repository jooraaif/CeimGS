/*
 CeimGS - Climbing warrior dispatch interface

 Types and declarations for climbing warrior dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBB_SCHEDULER_H
#define RASTAN_DCBB_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_dcbb_collision.h"
#include "rastan_dcbb_melee_runtime.h"
#include "rastan_dcbb_movement_runtime.h"
#include "rastan_dcbb_terrain_runtime.h"

typedef uint16_t (*RastanDcbbRngFn)(void *user);

typedef bool (*RastanDcbbCollisionInputFn)(
    RastanDcbIndex, const RastanDcbView*, RastanCollisionInput*, void*);

typedef void (*RastanDcbbCollisionResultFn)(
    RastanDcbIndex, const RastanDcbView*, uint16_t,
    const RastanCollisionActions*, void*);

typedef void (*RastanDcbbWeaponSubmitFn)(
    RastanDcbIndex, const RastanDcbbWeaponFrame*, void*);

typedef void (*RastanDcbbBodyShapeFn)(
    RastanDcbIndex, RastanShapeId, int16_t, int16_t, uint16_t, void*);

typedef void (*RastanDcbbSimpleFn)(RastanDcbIndex, void*);
typedef void (*RastanDcbbKilledFn)(RastanDcbIndex, uint16_t, void*);

typedef struct RastanDcbbSchedulerContext
{
    const RastanTerrainMemory *terrainMemory;
    int16_t playerX, playerY;

    RastanDcbbRngFn rng;
    void *rngUser;

    const struct RastanFireSwordSnapshotState *fireSwordSnapshotState;
    const RastanCollisionSharedState *collisionSharedState;

    RastanDcbbCollisionInputFn prepareCollisionInput;
    void *collisionInputUser;
    RastanDcbbCollisionResultFn consumeCollisionResult;
    void *collisionResultUser;

    RastanDcbbWeaponSubmitFn submitWeapon;
    void *weaponUser;
    uint16_t lowerBodyShape; /* per-update $FC9C publication */
    RastanDcbbBodyShapeFn submitBodyShape;
    void *bodyUser;

    RastanDcbbSimpleFn nonlethalHit;
    void *nonlethalUser;
    RastanDcbbKilledFn killed;
    void *killedUser;
    RastanDcbbSimpleFn offscreen;
    void *offscreenUser;
} RastanDcbbSchedulerContext;

typedef enum RastanDcbbScheduledResult
{
    RAST_DCBB_SCHEDULED_UNSUPPORTED = 0,
    RAST_DCBB_SCHEDULED_UPDATED,
    RAST_DCBB_SCHEDULED_KILLED,
    RAST_DCBB_SCHEDULED_OFFSCREEN
} RastanDcbbScheduledResult;

RastanDcbbScheduledResult Rastan_DcbbScheduledStep(
    RastanDcbIndex dcb, RastanDcbbSchedulerContext *context);

#endif

