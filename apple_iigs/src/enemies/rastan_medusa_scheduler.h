/*
 CeimGS - Medusa dispatch interface

 Types and declarations for medusa dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_MEDUSA_SCHEDULER_H
#define RASTAN_MEDUSA_SCHEDULER_H
#include <stdbool.h>
#include <stdint.h>
#include "rastan_medusa_collision.h"
#include "../mechanics/rastan_terrain_classifier.h"
#include "../mechanics/rastan_terrain_primitives.h"
#include "../effects/rastan_impact_runtime.h"
#include "../mechanics/rastan_dcb_view_event_gate.h"

typedef uint16_t (*RastanMedusaRngFn)(void *user);
typedef bool (*RastanMedusaCollisionInputFn)(
    RastanDcbIndex, const RastanDcbView*, RastanCollisionInput*, void*);
typedef void (*RastanMedusaCollisionResultFn)(
    RastanDcbIndex, const RastanDcbView*, uint16_t,
    const RastanCollisionActions*, void*);
typedef void (*RastanMedusaCompositeFn)(
    RastanDcbIndex, RastanShapeId, uint16_t, uint16_t, int16_t, int16_t, void*);
typedef void (*RastanMedusaShapeFn)(
    RastanDcbIndex, RastanShapeId, int16_t, int16_t, void*);
typedef void (*RastanMedusaSimpleDcbFn)(RastanDcbIndex, void*);
typedef void (*RastanMedusaKilledFn)(RastanDcbIndex, uint16_t, void*);

typedef struct RastanMedusaSchedulerContext
{
    const RastanTerrainProbeOps *terrainOps;
    const RastanTerrainMemory *terrainMemory;
    int16_t playerX, playerY;
    RastanMedusaRngFn rng;
    void *rngUser;
    const struct RastanFireSwordSnapshotState *fireSwordSnapshotState;
    const RastanCollisionSharedState *collisionSharedState;

    RastanMedusaCollisionInputFn prepareCollisionInput;
    void *collisionInputUser;
    RastanMedusaCollisionResultFn consumeCollisionResult;
    void *collisionResultUser;
    RastanMedusaCompositeFn submitComposite;
    void *compositeUser;
    RastanMedusaShapeFn submitShape;
    void *shapeUser;
    RastanMedusaSimpleDcbFn spawnedGas;
    void *spawnUser;
    RastanMedusaSimpleDcbFn nonlethalHit;
    void *nonlethalUser;
    RastanMedusaKilledFn killed;
    void *killedUser;
    RastanMedusaSimpleDcbFn offscreen;
    void *offscreenUser;
    const RastanDcbViewEventServices *viewEventServices;
    /* Historical ABI only; Pass315 never selects this impact callback. */
    RastanMedusaSimpleDcbFn impactFirstFrame; void *impactUser;
} RastanMedusaSchedulerContext;

typedef enum RastanMedusaScheduledResult
{
    RAST_MEDUSA_SCHEDULED_UNSUPPORTED = 0,
    RAST_MEDUSA_SCHEDULED_UPDATED,
    RAST_MEDUSA_SCHEDULED_KILLED,
    RAST_MEDUSA_SCHEDULED_OFFSCREEN
} RastanMedusaScheduledResult;

typedef enum RastanMedusaGasScheduledResult
{
    RAST_MEDUSA_GAS_UNSUPPORTED = 0,
    RAST_MEDUSA_GAS_UPDATED,
    RAST_MEDUSA_GAS_IMPACT
} RastanMedusaGasScheduledResult;

RastanMedusaScheduledResult Rastan_MedusaScheduledStep(
    RastanDcbIndex, RastanMedusaSchedulerContext*);
RastanMedusaGasScheduledResult Rastan_MedusaGasScheduledStep(
    RastanDcbIndex, RastanMedusaSchedulerContext*);
#endif
