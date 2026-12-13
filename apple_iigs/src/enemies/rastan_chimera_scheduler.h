/*
 CeimGS - Chimera dispatch interface

 Types and declarations for chimera dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CHIMERA_SCHEDULER_H
#define RASTAN_CHIMERA_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>
#include "../audio/rastan_audio_services.h"

#include "rastan_chimera_runtime.h"
#include "rastan_chimera_collision.h"
#include "../mechanics/rastan_resident_ground_terrain.h"
#include "../effects/rastan_impact_runtime.h"
#include "../mechanics/rastan_dcb_view_event_gate.h"

typedef uint16_t (*RastanChimeraRngFn)(void *user);

typedef bool (*RastanChimeraCollisionInputFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *actor,
    RastanCollisionInput *input,
    void *user);

typedef void (*RastanChimeraCollisionResultFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *actor,
    uint16_t resultWord,
    const RastanCollisionActions *actions,
    void *user);

typedef void (*RastanChimeraKilledFn)(
    RastanDcbIndex dcb,
    uint16_t scoreUnits,
    void *user);

typedef void (*RastanChimeraOffscreenFn)(
    RastanDcbIndex dcb,
    void *user);

typedef void (*RastanChimeraFireballSpawnedFn)(
    RastanDcbIndex parent,
    RastanDcbIndex child,
    const RastanChimeraFireballSpawn *spawn,
    void *user);

typedef void (*RastanChimeraShapeFn)(
    RastanDcbIndex dcb,
    RastanShapeId shape,
    int16_t x,
    int16_t y,
    void *user);

typedef void (*RastanChimeraRawSpawnServiceFn)(
    uint16_t a,
    uint16_t x,
    uint16_t y,
    void *user);

typedef void (*RastanChimeraImpactFirstFrameFn)(
    RastanDcbIndex dcb,
    void *user);

typedef struct RastanChimeraSchedulerContext
{
    const RastanTerrainProbeOps *terrainOps;
    const RastanTerrainMemory *terrainMemory;

    int16_t playerX;
    int16_t playerY;

    RastanChimeraRngFn rng;
    void *rngUser;

    const struct RastanFireSwordSnapshotState *fireSwordSnapshotState;
    const RastanCollisionSharedState *collisionSharedState;

    RastanChimeraCollisionInputFn prepareCollisionInput;
    void *collisionInputUser;
    RastanChimeraCollisionResultFn consumeCollisionResult;
    void *collisionResultUser;

    RastanChimeraKilledFn killed;
    void *killedUser;
    RastanChimeraOffscreenFn offscreen;
    void *offscreenUser;

    RastanChimeraFireballSpawnedFn fireballSpawned;
    void *fireballSpawnedUser;

    RastanChimeraShapeFn submitShape;
    void *shapeUser;

    const RastanAudioServices *audioServices;

    /* Historical ABI only; Pass185 never selects this raw audio callback. */
    RastanChimeraRawSpawnServiceFn rawSpawnService;
    void *rawSpawnServiceUser;

    const RastanDcbViewEventServices *viewEventServices;
    /* Historical ABI only; Pass315 never selects this impact callback. */
    RastanChimeraImpactFirstFrameFn impactFirstFrame;
    void *impactUser;
    /* Optional host admission after the original range/RNG gate. */
    bool (*allowAttack)(void *user);
    void *attackUser;
} RastanChimeraSchedulerContext;

typedef enum RastanChimeraScheduledResult
{
    RAST_CHIMERA_SCHEDULED_UNSUPPORTED = 0,
    RAST_CHIMERA_SCHEDULED_UPDATED,
    RAST_CHIMERA_SCHEDULED_KILLED,
    RAST_CHIMERA_SCHEDULED_OFFSCREEN
} RastanChimeraScheduledResult;

typedef enum RastanChimeraFireballScheduledResult
{
    RAST_CHIMERA_FIREBALL_UNSUPPORTED = 0,
    RAST_CHIMERA_FIREBALL_UPDATED,
    RAST_CHIMERA_FIREBALL_IMPACT
} RastanChimeraFireballScheduledResult;

RastanChimeraScheduledResult Rastan_ChimeraScheduledStep(
    RastanDcbIndex dcb,
    RastanChimeraSchedulerContext *context);

RastanChimeraFireballScheduledResult
Rastan_ChimeraFireballScheduledStep(
    RastanDcbIndex dcb,
    RastanChimeraSchedulerContext *context);

#endif
