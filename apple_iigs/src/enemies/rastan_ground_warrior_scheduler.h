/*
 CeimGS - Ground warrior dispatch interface

 Types and declarations for ground warrior dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_GROUND_WARRIOR_SCHEDULER_H
#define RASTAN_GROUND_WARRIOR_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>

#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_resident_ground_warriors_runtime.h"
#include "rastan_ground_warrior_collision.h"
#include "../mechanics/rastan_resident_ground_terrain.h"

typedef uint16_t (*RastanGroundWarriorRngFn)(void *user);

typedef bool (*RastanGroundWarriorCollisionInputFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *actor,
    RastanCollisionInput *input,
    void *user);

typedef void (*RastanGroundWarriorCollisionResultFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *actor,
    const RastanGroundWarriorCollisionOutcome *outcome,
    void *user);

typedef void (*RastanGroundWarriorKilledFn)(
    RastanDcbIndex dcb,
    RastanDcbType type,
    uint16_t scoreUnits,
    void *user);

typedef void (*RastanGroundWarriorOffscreenFn)(
    RastanDcbIndex dcb,
    RastanDcbType type,
    void *user);

typedef struct RastanGroundWarriorSchedulerContext
{
    uint16_t lowerBodyShape; /* resident $A3A3/$A8EF draw publication */
    const RastanTerrainProbeOps *terrainOps;
    const RastanTerrainMemory *terrainMemory;

    int16_t playerX;
    int16_t playerY;

    RastanGroundWarriorRngFn rng;
    void *rngUser;

    const struct RastanFireSwordSnapshotState *fireSwordSnapshotState;
    const RastanCollisionSharedState *collisionSharedState;

    RastanGroundWarriorCollisionInputFn prepareCollisionInput;
    void *collisionInputUser;

    RastanGroundWarriorCollisionResultFn consumeCollisionResult;
    void *collisionResultUser;

    RastanGroundWarriorKilledFn killed;
    void *killedUser;

    RastanGroundWarriorOffscreenFn offscreen;
    void *offscreenUser;

    /* Optional host policy at the native ground attack admission boundary.
     * NULL preserves the released decision and all active attack updates. */
    bool (*allowAttack)(RastanDcbIndex dcb, const RastanDcbView *actor, void *user);
    void *attackUser;
    /* Optional host permission outside the native ground attack envelope. */
    bool (*allowEarlyAttack)(RastanDcbIndex dcb, const RastanDcbView *actor, void *user);
    /* Optional ground warrior cliff launch and single airborne body/weapon query.
     * Zero/NULL leaves the released motion and collision paths unchanged. */
    bool cliffLeap;
    uint16_t (*airAttack)(RastanDcbIndex dcb, RastanDcbView *actor, void *user);
    uint16_t airAttackFrame; /* one-based pose publication, zero = none */
} RastanGroundWarriorSchedulerContext;

typedef enum RastanGroundWarriorStepResult
{
    RAST_GW_STEP_UNSUPPORTED = 0,
    RAST_GW_STEP_UPDATED,
    RAST_GW_STEP_KILLED,
    RAST_GW_STEP_OFFSCREEN
} RastanGroundWarriorStepResult;

/*
 * One complete shipping-style scheduled update for resident `$02/$1E`.
 *
 * This adapter supplies:
 * - real terrain classification;
 * - same-update locomotion tail transitions;
 * - attack decision/start;
 * - attack-frame progression;
 * - normal or active-secondary `$3FC1` collision;
 * - one-hit reward classification.
 */
RastanGroundWarriorStepResult Rastan_GroundWarriorScheduledStep(
    RastanDcbIndex dcb,
    RastanGroundWarriorSchedulerContext *context);

#endif

