/*
 CeimGS - Breakable block dispatch interface

 Types and declarations for breakable block dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_BREAKABLE_BLOCK_SCHEDULER_H
#define RASTAN_BREAKABLE_BLOCK_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>
#include "../audio/rastan_audio_services.h"

#include "rastan_breakable_block_runtime.h"
#include "rastan_breakable_stage_state.h"
#include "rastan_collision_runtime.h"

typedef enum RastanBreakableScheduledResult
{
    RAST_BREAKABLE_SCHEDULED_UNSUPPORTED = 0,
    RAST_BREAKABLE_SCHEDULED_UPDATED,
    RAST_BREAKABLE_SCHEDULED_BROKEN,
    RAST_BREAKABLE_SCHEDULED_FREED
} RastanBreakableScheduledResult;

typedef void (*RastanBreakablePrepareCollisionFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *block,
    RastanCollisionInput *input,
    void *user);

typedef void (*RastanBreakableConsumeCollisionFn)(
    RastanDcbIndex dcb,
    RastanDcbView *block,
    uint16_t resultWord,
    const RastanCollisionActions *actions,
    void *user);

typedef void (*RastanBreakableSubmitShapeFn)(
    RastanDcbIndex dcb,
    RastanShapeId shape,
    int16_t x,
    int16_t y,
    void *user);

/* Legacy compatibility fallback for the Pass152-typed FLG mutation. */
typedef void (*RastanBreakableBank6Bit15Fn)(
    RastanDcbIndex dcb,
    uint16_t xtra1Index,
    bool setBit15,
    void *user);

/* Legacy compatibility fallback for the Pass152-typed XTRA5 mutation. */
typedef void (*RastanBreakableRawWordOrFn)(
    RastanDcbIndex dcb,
    uint16_t rawAddress,
    uint16_t mask,
    void *user);

/* Exact hit transition service: A=$11DA, X=$FFFF, Y=$FF01, JSL $03:0087. */
typedef void (*RastanBreakableRawTransitionFn)(
    RastanDcbIndex dcb,
    uint16_t a,
    uint16_t x,
    uint16_t y,
    void *user);

typedef struct RastanBreakableSchedulerContext
{
    uint16_t playerAction2;
    uint16_t playerX;
    uint16_t playerY;

    RastanBreakablePrepareCollisionFn prepareCollisionInput;
    void *collisionInputUser;

    RastanBreakableConsumeCollisionFn consumeCollisionResult;
    void *collisionResultUser;

    RastanBreakableSubmitShapeFn submitShape;
    void *shapeUser;

    /* Pass152 typed owner; mandatory for live STEP1==0 execution after Pass316. */
    const RastanBreakableStageStateServices *stageState;

    /* Historical ABI only; Pass316 never selects these raw stage-state callbacks. */
    RastanBreakableBank6Bit15Fn updateBank6Bit15;
    void *bank6User;

    RastanBreakableRawWordOrFn rawWordOr;
    void *rawWordUser;

    const RastanAudioServices *audioServices;

    /* Historical ABI only; Pass185 never selects this raw audio callback. */
    RastanBreakableRawTransitionFn rawTransitionService;
    void *rawTransitionUser;
} RastanBreakableSchedulerContext;

/* Exact X-side record patched at shipping $03:624E. */
RastanCollisionBodyRecord Rastan_BreakableBuildCollisionBody(
    const RastanDcbView *block);

/* Exact unsigned 16-bit player gate controlling bank-6 bit $8000 at STEP1 0. */
bool Rastan_BreakableLiveBank6Bit15(
    uint16_t playerAction2,
    uint16_t playerX,
    uint16_t playerY,
    uint16_t blockXtra2,
    uint16_t blockXtra3);

RastanBreakableScheduledResult Rastan_BreakableScheduledStep(
    RastanDcbIndex dcb,
    RastanBreakableSchedulerContext *ctx);

#endif
