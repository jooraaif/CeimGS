/*
 CeimGS - Item dispatch interface

 Types and declarations for item dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_ITEM_SCHEDULER_H
#define RASTAN_ITEM_SCHEDULER_H

#include <stdint.h>
#include "../audio/rastan_audio_services.h"

#include "rastan_item_effect_runtime.h"
#include "../dcb/rastan_dcb_runtime.h"
#include "../mechanics/rastan_collision_runtime.h"

enum
{
    RAST_RANDOM_ITEM_TYPE = 0x005C,
    RAST_RANDOM_ITEM_INITIAL_LIFETIME = 0x0078,

    RAST_ITEM_SERVICE_NORMAL_PICKUP = 0x0301B1,
    RAST_ITEM_SERVICE_GENERIC       = 0x030087,

    RAST_ITEM_NORMAL_FEEDBACK_A = 0xC02D,
    RAST_ITEM_NORMAL_FEEDBACK_X = 0xFFFF,
    RAST_ITEM_NORMAL_FEEDBACK_Y = 0xFF01,

    RAST_ITEM_POISON_DEATH_A = 0x1000,
    RAST_ITEM_POISON_DEATH_X = 0xFFFF,
    RAST_ITEM_POISON_DEATH_Y = 0xFF00,

    RAST_ITEM_POISON_FEEDBACK_A = 0x10C3,
    RAST_ITEM_POISON_FEEDBACK_X = 0xFFFF,
    RAST_ITEM_POISON_FEEDBACK_Y = 0xFF05
};

typedef enum RastanItemScheduledResult
{
    RAST_ITEM_SCHEDULED_UNSUPPORTED = 0,
    RAST_ITEM_SCHEDULED_UPDATED,
    RAST_ITEM_SCHEDULED_COLLECTION_REJECTED,
    RAST_ITEM_SCHEDULED_COLLECTED,
    RAST_ITEM_SCHEDULED_EXPIRED
} RastanItemScheduledResult;

typedef void (*RastanItemPrepareCollisionFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *item,
    RastanCollisionInput *input,
    void *user);

typedef void (*RastanItemConsumeCollisionFn)(
    RastanDcbIndex dcb,
    RastanDcbView *item,
    uint16_t resultWord,
    const RastanCollisionActions *actions,
    void *user);

typedef void (*RastanItemSubmitShapeFn)(
    RastanDcbIndex dcb,
    uint16_t shape,
    int16_t x,
    int16_t y,
    const RastanDcbView *item,
    void *user);

typedef void (*RastanItemResidentHelperFn)(
    uint16_t address,
    RastanItemEffectState *state,
    void *user);

typedef void (*RastanItemRawServiceFn)(
    uint32_t address,
    uint16_t a,
    uint16_t x,
    uint16_t y,
    RastanItemEffectState *state,
    void *user);

typedef void (*RastanItemAwardScoreFn)(
    uint16_t scoreUnits,
    RastanItemEffectState *state,
    void *user);

typedef struct RastanItemSchedulerContext
{
    RastanItemEffectState *state;
    uint32_t currentScore;

    RastanItemPrepareCollisionFn prepareCollisionInput;
    void *collisionInputUser;

    RastanItemConsumeCollisionFn consumeCollisionResult;
    void *collisionResultUser;

    RastanItemSubmitShapeFn submitShape;
    void *shapeUser;

    RastanItemResidentHelperFn callResidentHelper;
    void *helperUser;

    const RastanAudioServices *audioServices;

    /* Historical ABI only; Pass185 never selects this raw audio callback. */
    RastanItemRawServiceFn callRawService;
    void *serviceUser;

    RastanItemAwardScoreFn awardScore;
    void *scoreUser;

    /* Publish the successful item effect before HUD/audio/score callbacks.
     * Optional for standalone callers; zero-initialize the context. */
    void (*publishEffect)(RastanItemEffectState *state, void *user);
    void *publishEffectUser;
} RastanItemSchedulerContext;

/* Exact $3A5D body record patched with item X/Y before $3FC1. */
RastanCollisionBodyRecord Rastan_ItemBuildCollisionBody(
    const RastanDcbView *item);

/* Exact $3BC0 shape-table lookup for even Action1 offsets $00..$3E. */
int Rastan_ItemShapeForAction1(uint16_t action1, uint16_t *shapeOut);

RastanItemScheduledResult Rastan_ItemScheduledStep(
    RastanDcbIndex dcb,
    RastanItemSchedulerContext *ctx);

#endif
