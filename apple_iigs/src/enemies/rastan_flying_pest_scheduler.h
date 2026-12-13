/*
 CeimGS - Flying pest dispatch interface

 Types and declarations for flying pest dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_FLYING_PEST_SCHEDULER_H
#define RASTAN_FLYING_PEST_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_resident_flying_runtime.h"
#include "../mechanics/rastan_collision_runtime.h"
#include "../effects/rastan_impact_runtime.h"
#include "../mechanics/rastan_dcb_view_event_gate.h"

enum
{
    RAST_PEST_BODY_RECORD_ADDR = 0xC5DD
};

extern const RastanCollisionBodyRecord g_rastanPestBodyTemplate;

typedef uint16_t (*RastanPestRngFn)(void *user);
typedef uint16_t (*RastanPestRawDpBAFn)(void *user);

typedef bool (*RastanPestCollisionInputFn)(
    RastanDcbIndex, const RastanDcbView*, RastanCollisionInput*, void*);

typedef void (*RastanPestCollisionResultFn)(
    RastanDcbIndex, const RastanDcbView*, uint16_t,
    const RastanCollisionActions*, void*);

typedef void (*RastanPestShapeFn)(
    RastanDcbIndex, RastanShapeId, int16_t, int16_t, void*);

typedef void (*RastanPestScoreFn)(
    RastanDcbIndex, uint16_t scoreUnits, void*);

typedef void (*RastanPestSimpleFn)(RastanDcbIndex, void*);

/*
 * Pre-Pass148 compatibility hooks for the former opaque $4575/$03:0087 boundary.
 * Pass314 retains these members for source/ABI history only. Production scheduler
 * code never selects them; Pass148 viewEventServices is the sole executable owner.
 */
typedef bool (*RastanPestAuxGateFn)(
    RastanDcbIndex, const RastanDcbView*, void*);
typedef void (*RastanPestRawServiceFn)(
    uint16_t a, uint16_t x, uint16_t y, void*);

typedef struct RastanPestSchedulerContext
{
    int16_t playerX, playerY;

    RastanPestRngFn rng;
    void *rngUser;
    RastanPestRawDpBAFn rawDpBA;
    void *rawDpBAUser;

    const RastanCollisionSharedState *collisionSharedState;
    /* Historical/direct focused-test compatibility only when typed state is absent. */
    RastanPestCollisionInputFn prepareCollisionInput;
    void *collisionInputUser;
    RastanPestCollisionResultFn consumeCollisionResult;
    void *collisionResultUser;

    RastanPestShapeFn submitShape;
    void *shapeUser;
    RastanPestScoreFn score;
    void *scoreUser;
    const RastanDcbViewEventServices *viewEventServices;
    /* Historical ABI only; Pass315 never selects this impact callback. */
    RastanPestSimpleFn impactFirstFrame; void *impactUser;

    RastanPestAuxGateFn queryAuxGate;
    void *auxGateUser;
    RastanPestRawServiceFn rawService;
    void *rawServiceUser;
    /* Appended so existing context member order remains intact. */
    const struct RastanFireSwordSnapshotState *fireSwordSnapshotState;
} RastanPestSchedulerContext;

typedef enum RastanPestScheduledResult
{
    RAST_PEST_SCHEDULED_UNSUPPORTED = 0,
    RAST_PEST_SCHEDULED_UPDATED,
    RAST_PEST_SCHEDULED_IMPACT
} RastanPestScheduledResult;

RastanPestScheduledResult Rastan_PestScheduledStep(
    RastanDcbIndex dcb, RastanPestSchedulerContext *context);

#endif

