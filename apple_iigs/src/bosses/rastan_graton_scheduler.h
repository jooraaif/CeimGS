/*
 CeimGS - Graton boss dispatch interface

 Types and declarations for graton boss dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_GRATON_SCHEDULER_H
#define RASTAN_GRATON_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_graton_runtime.h"
#include "../mechanics/rastan_collision_runtime.h"
#include "../mechanics/rastan_terrain_classifier.h"
#include "../progression/rastan_score.h"
#include "../rendering/rastan_draw_queue.h"

typedef uint16_t (*RastanGratonRngFn)(void *user);

typedef bool (*RastanGratonCollisionInputFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *graton,
    RastanCollisionInput *input,
    void *user);

typedef void (*RastanGratonCollisionResultFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *graton,
    uint16_t resultWord,
    const RastanCollisionActions *actions,
    void *user);

typedef bool (*RastanGratonWaveFn)(
    RastanDcbIndex sourceDcb,
    uint16_t rawA,
    uint16_t rawX,
    uint16_t rawY,
    void *user);

typedef struct RastanGratonSchedulerContext
{
    /* Overlay-private $EC00..$EC18 state seeded by Pass151. */
    RastanGratonKnifeSystem *knives;

    /* Exact shared $A2C9/$368C backend. */
    const RastanTerrainProbeOps *terrainOps;

    /* Shared $34F1 / Pass48 draw-queue backend. */
    RastanDrawQueues *queues;
    const uint16_t *groupBase128;
    uint16_t virtualX;
    uint16_t virtualY;
    uint16_t rawScreenOffset2A31;

    /* Shipping direct-page camera lanes used by DCB1's private knife system. */
    int16_t rawDp6E;
    int16_t rawDp70;

    RastanGratonRngFn rng;
    void *rngUser;

    /* Shared Pass3FC1 input/action bridge. */
    RastanGratonCollisionInputFn prepareCollisionInput;
    void *collisionInputUser;
    RastanGratonCollisionResultFn consumeCollisionResult;
    void *collisionResultUser;

    /* Shared $3498 score state. */
    RastanScoreState *scoreState;
    int necklaceActive;

    /* Optional exact $03:01B1 side-effect bridge. */
    RastanGratonWaveFn waveService;
    void *waveUser;

    /* Optional production publication immediately after $3498, before
     * $39E9 and $4520. Zero-initialize contexts without a consumer. */
    void (*scorePublished)(bool extraLifeGranted, void *user);
    void *scorePublishedUser;
} RastanGratonSchedulerContext;

typedef enum RastanGratonScheduledStatus
{
    RAST_GRATON_SCHEDULED_UNSUPPORTED = 0,
    RAST_GRATON_SCHEDULED_UPDATED,
    RAST_GRATON_SCHEDULED_KILLED,
    RAST_GRATON_SCHEDULED_DRAW_ERROR,
    RAST_GRATON_SCHEDULED_COLLISION_ERROR,
    RAST_GRATON_SCHEDULED_INVALID_STATE,
    RAST_GRATON_SCHEDULED_POST_BOSS_ALLOC_ERROR
} RastanGratonScheduledStatus;

typedef struct RastanGratonScheduledResult
{
    RastanGratonScheduledStatus status;
    uint16_t drawAttempts;
    uint16_t drawQueued;
    uint16_t drawClipped;
    uint16_t collisionCalls;
    uint16_t warningKnifeDraws;
    uint16_t activeKnifeDraws;
    bool nonlethalWaveRequested;
    bool nonlethalWaveSubmitted;
    bool deathWaveRequested;
    bool deathWaveSubmitted;
    bool extraLifeGranted;
    RastanDcbIndex postBossDcb;
} RastanGratonScheduledResult;

/* Exact DCB1 local indirect tables. */
bool Rastan_GratonHandlerForAction1(uint16_t action1, uint16_t *handlerOut);
bool Rastan_GratonHandlerForAction2(uint16_t action2, uint16_t *handlerOut);

/* Exact $F2EC caller scratch used before $A2C9/$368C. */
RastanTerrainProbeSetup Rastan_GratonBuildTerrainProbe(
    const RastanDcbView *graton);

/*
 * Portable whole-owner execution for DCB1 $03:EC57, reached from permanent
 * DODCBS type $54.  `drawQueueSelector` is the DP-$42 selector published by
 * $02:33F1 before the overlay handler begins.
 */
RastanGratonScheduledResult Rastan_GratonScheduledStep(
    RastanDcbIndex dcb,
    uint16_t drawQueueSelector,
    RastanGratonSchedulerContext *ctx);

#endif
