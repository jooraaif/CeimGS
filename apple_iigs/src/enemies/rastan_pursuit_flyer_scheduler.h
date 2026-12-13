/*
 CeimGS - Pursuit flyer dispatch interface

 Types and declarations for pursuit flyer dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PURSUIT_FLYER_SCHEDULER_H
#define RASTAN_PURSUIT_FLYER_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>

#include "../mechanics/rastan_collision_runtime.h"
#include "rastan_resident_flying_runtime.h"

typedef enum RastanPursuitFlyerAction2
{
    RAST_PURSUIT_FLYER_ACTION2_PROXIMITY = 0x00,
    RAST_PURSUIT_FLYER_ACTION2_ATTACK    = 0x02
} RastanPursuitFlyerAction2;

enum
{
    RAST_PURSUIT_ATTACK_STEPS = 7,
    RAST_PURSUIT_ATTACK_RANGE = 32,
    RAST_PURSUIT_REORIENT_RANGE = 160
};

/*
 * Shipping $BCEA/$C1E0 work record. This is renderer/compositor work data,
 * NOT the X-side body record passed to collision service $3FC1.
 */
typedef struct RastanPursuitFlyerRenderWork
{
    int16_t originX;
    int16_t originY;
    uint16_t face;
    int16_t left;
    int16_t right;
    int16_t top;
    int16_t bottom;
} RastanPursuitFlyerRenderWork;

typedef enum RastanPursuitCollisionPhase
{
    RAST_PURSUIT_COLLISION_PRIMARY = 0,
    RAST_PURSUIT_COLLISION_ATTACK
} RastanPursuitCollisionPhase;

typedef enum RastanPursuitScheduledResult
{
    RAST_PURSUIT_SCHEDULED_UNSUPPORTED = 0,
    RAST_PURSUIT_SCHEDULED_UPDATED,
    RAST_PURSUIT_SCHEDULED_KILLED
} RastanPursuitScheduledResult;

typedef uint16_t (*RastanPursuitRngFn)(void *user);

typedef void (*RastanPursuitPrepareCollisionFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *flyer,
    RastanCollisionInput *input,
    void *user);

typedef void (*RastanPursuitConsumeCollisionFn)(
    RastanDcbIndex dcb,
    RastanDcbView *flyer,
    RastanPursuitCollisionPhase phase,
    uint16_t resultWord,
    const RastanCollisionActions *actions,
    void *user);

typedef void (*RastanPursuitSubmitRenderFn)(
    RastanDcbIndex dcb,
    RastanPursuitFlyerKind kind,
    const RastanPursuitFlyerRenderWork *work,
    uint16_t flightSelector,
    uint16_t attackSelector,
    const RastanDcbView *flyer,
    void *user);

typedef void (*RastanPursuitAwardScoreFn)(
    RastanDcbIndex dcb,
    uint16_t scoreUnits,
    void *user);

typedef void (*RastanPursuitDestroyFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *flyer,
    void *user);

typedef struct RastanPursuitFlyerSchedulerContext
{
    int16_t playerX;
    int16_t playerY;

    RastanPursuitRngFn rng;
    void *rngUser;

    /* Required: shipping $3FC1 is integral to every supported update.
     * Called per query, with context coordinates as defaults. The provider
     * may replace these with the live slot-zero pose; never overwrite its
     * freshly prepared body coordinates with an earlier movement snapshot. */
    RastanPursuitPrepareCollisionFn prepareCollisionInput;
    void *collisionInputUser;

    RastanPursuitConsumeCollisionFn consumeCollisionResult;
    void *collisionResultUser;

    RastanPursuitSubmitRenderFn submitRender;
    void *renderUser;

    RastanPursuitAwardScoreFn awardScore;
    void *scoreUser;

    /* External boundary for common no-random-drop destruction service $39E9. */
    RastanPursuitDestroyFn destroy;
    void *destroyUser;

    /* Optional host policy: veto only NEW attacks. NULL preserves retail. */
    bool (*allowAttack)(RastanDcbIndex dcb, const RastanDcbView *flyer, void *user);
    void *attackUser;
} RastanPursuitFlyerSchedulerContext;

/* Exact renderer-work builder at shipping $BCEA/$C1E0. */
RastanPursuitFlyerRenderWork Rastan_PursuitFlyerBuildRenderWork(
    const RastanDcbView *flyer);

/*
 * Exact X-side body record actually passed to $3FC1 by $BD1D/$C213:
 * current X,Y; -3..+3 / -16..0; channels 12/4.
 */
RastanCollisionBodyRecord Rastan_PursuitFlyerBuildCollisionBody(
    const RastanDcbView *flyer);

/* Shared 2-facing x 7-step Action2 attack secondary records. */
extern const RastanCollisionSecondaryRecord
    g_rastanPursuitFlyerAttackHitbox[2][RAST_PURSUIT_ATTACK_STEPS];

/* Shared Action2 attack shape selectors for old STEP2 0..6. */
extern const uint16_t
    g_rastanPursuitFlyerAttackSelectors[RAST_PURSUIT_ATTACK_STEPS];

/* Exact fine-state facing + 1/64 XTRA1 retarget helper at shipping $A276. */
void Rastan_PursuitFlyerFineRetarget(
    RastanDcbView *flyer,
    int16_t playerX,
    uint16_t rngWord);

RastanPursuitScheduledResult Rastan_PursuitFlyerScheduledStep(
    RastanDcbIndex dcb,
    RastanPursuitFlyerKind kind,
    RastanPursuitFlyerSchedulerContext *ctx);

#endif
