/*
 CeimGS - Graton boss dispatch

 Coordinate the original Graton action sequence and associated services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_graton_scheduler.h"
#include "../enemies/rastan_resident_range.h"

#include <stddef.h>
#include <string.h>

#include "../progression/rastan_post_boss_runtime.h"

static const uint16_t kAction1Handlers[7] = {
    0xEC71u, 0xEC7Au, 0xED38u, 0xED94u, 0xEDE2u, 0xEE28u, 0xEE7Au
};

static const uint16_t kAction2Handlers[4] = {
    0xEFA9u, 0xEF17u, 0xEEE6u, 0xEF14u
};

static const uint16_t kGroundShapes[8] = {
    0x0914u, 0x0914u, 0x0915u, 0x0915u,
    0x0914u, 0x0914u, 0x0915u, 0x0915u
};

static const uint16_t kIntroShapes[9] = {
    0x0903u, 0x0903u, 0x0903u,
    0x0904u, 0x0904u, 0x0904u,
    0x0905u, 0x0905u, 0x0905u
};

static const uint16_t kThrustSelectors[9] = {
    12u, 14u, 16u, 16u, 16u, 14u, 14u, 12u, 12u
};

static const uint16_t kLongSelectors[18] = {
    8u,6u,4u,6u,8u,10u,
    8u,6u,4u,6u,8u,10u,
    8u,6u,4u,6u,8u,10u
};

typedef struct GratonUpperPiece
{
    int16_t dx;
    int16_t dy;
    uint16_t shape;
} GratonUpperPiece;

typedef struct GratonUpperPlan
{
    uint16_t count;
    GratonUpperPiece piece[2];
} GratonUpperPlan;

/* $F0A2/$F0B4 pointer tables + $F0C6..$F1D8 descriptor lists. */
static const uint16_t kUpperPrimary[9] = {
    0x090Cu,0x090Eu,0x0910u,0x0911u,0x0912u,
    0x0913u,0x0906u,0x090Au,0x0908u
};
static const uint16_t kUpperSecondary[9] = {
    0x090Du,0x090Fu,0u,0u,0u,0u,0x0907u,0x090Bu,0x0909u
};

static const RastanCollisionBodyRecord kBodyCollisionTemplate = {
    0u,0u,-2,3,-15,20,8u,4u
};
static const RastanCollisionSecondaryRecord kThrustSecondaryFace0 = {
    -35,0,-5,8,-30,0
};
static const RastanCollisionSecondaryRecord kThrustSecondaryFace8000 = {
    0,35,-5,8,30,0
};
static const RastanCollisionBodyRecord kKnifeCollisionTemplate = {
    0u,0u,1,-1,-1,-1,8u,0u
};
static const RastanCollisionSecondaryRecord kKnifeSecondary = {
    -1,1,0,10,0,0
};

static RastanGratonScheduledResult make_result(
    RastanGratonScheduledStatus status)
{
    RastanGratonScheduledResult r;
    memset(&r, 0, sizeof(r));
    r.status = status;
    r.postBossDcb = RASTAN_DCB_INVALID_INDEX;
    return r;
}

static uint16_t next_rng(RastanGratonSchedulerContext *ctx)
{
    return ctx->rng(ctx->rngUser);
}

static uint16_t shape_face(uint16_t shape, uint16_t face)
{
    return (uint16_t)(shape | (face & 0x8000u));
}

static bool read_player(RastanDcbView *player)
{
    if (player == NULL)
        return false;
    *player = Rastan_DcbRead(0u);
    return player->type == 0u;
}

bool Rastan_GratonHandlerForAction1(uint16_t action1, uint16_t *handlerOut)
{
    unsigned index;
    if ((action1 & 1u) != 0u || action1 > 0x000Cu)
        return false;
    index = (unsigned)(action1 >> 1);
    if (handlerOut != NULL)
        *handlerOut = kAction1Handlers[index];
    return true;
}

bool Rastan_GratonHandlerForAction2(uint16_t action2, uint16_t *handlerOut)
{
    unsigned index;
    if ((action2 & 1u) != 0u || action2 > 0x0006u)
        return false;
    index = (unsigned)(action2 >> 1);
    if (handlerOut != NULL)
        *handlerOut = kAction2Handlers[index];
    return true;
}

RastanTerrainProbeSetup Rastan_GratonBuildTerrainProbe(
    const RastanDcbView *graton)
{
    RastanTerrainProbeSetup setup;
    memset(&setup, 0, sizeof(setup));
    if (graton == NULL)
        return setup;

    setup.anchorY = graton->y;
    setup.anchorX = (int16_t)(graton->x +
        (((int16_t)graton->xtra1 < 0) ? -8 : 8));
    setup.raw50 = -15;
    setup.raw52 = 32;
    setup.raw54 = -2;
    setup.raw56 = 3;
    return setup;
}

static int submit_shape(
    RastanDcbIndex dcb,
    uint16_t selector,
    uint16_t rawShape,
    int16_t x,
    int16_t y,
    RastanGratonSchedulerContext *ctx,
    RastanGratonScheduledResult *result)
{
    RastanDrawSubmitStatus s;
    (void)dcb;

    ++result->drawAttempts;
    s = Rastan_DrawSubmit(
        ctx->queues,
        ctx->groupBase128,
        rawShape,
        (uint16_t)x,
        (uint16_t)y,
        ctx->virtualX,
        ctx->virtualY,
        ctx->rawScreenOffset2A31,
        selector,
        NULL);

    if (s == RAST_DRAW_QUEUED)
    {
        ++result->drawQueued;
        return 1;
    }
    if (s == RAST_DRAW_CLIPPED)
    {
        ++result->drawClipped;
        return 1;
    }

    result->status = RAST_GRATON_SCHEDULED_DRAW_ERROR;
    return 0;
}

static bool prepare_collision(
    RastanDcbIndex dcb,
    const RastanDcbView *graton,
    RastanGratonSchedulerContext *ctx,
    RastanCollisionInput *input)
{
    memset(input, 0, sizeof(*input));
    if (!ctx->prepareCollisionInput(
            dcb, graton, input, ctx->collisionInputUser))
        return false;

    /* These lanes are owned by the scheduled target, not by the host bridge. */
    input->targetType = graton->type;
    input->targetTimer = graton->timer;
    return true;
}

static bool evaluate_collision(
    RastanDcbIndex dcb,
    RastanDcbView *graton,
    const RastanCollisionBodyRecord *bodyTemplate,
    const RastanCollisionSecondaryRecord *secondary,
    int16_t originX,
    int16_t originY,
    RastanGratonSchedulerContext *ctx,
    RastanGratonScheduledResult *result,
    uint16_t *wordOut)
{
    RastanCollisionBodyRecord body = *bodyTemplate;
    RastanCollisionInput input;
    RastanCollisionActions actions;
    uint16_t word;

    if (!prepare_collision(dcb, graton, ctx, &input))
        return false;

    body.originX = (uint16_t)originX;
    body.originY = (uint16_t)originY;
    word = Rastan_EvaluateCollision(&body, secondary, &input, &actions);
    ++result->collisionCalls;

    Rastan_CollisionImportTargetWrites(dcb, graton, &actions);

    ctx->consumeCollisionResult(
        dcb, graton, word, &actions, ctx->collisionResultUser);
    if (wordOut != NULL)
        *wordOut = word;
    return true;
}

static void request_wave(
    RastanDcbIndex dcb,
    uint16_t rawA,
    uint16_t rawX,
    uint16_t rawY,
    bool *requested,
    bool *submitted,
    RastanGratonSchedulerContext *ctx)
{
    *requested = true;
    if (ctx->waveService != NULL)
        *submitted = ctx->waveService(
            dcb, rawA, rawX, rawY, ctx->waveUser);
}

static RastanGratonScheduledStatus kill_graton(
    RastanDcbIndex dcb,
    uint16_t queueSelector,
    RastanDcbView *graton,
    RastanGratonSchedulerContext *ctx,
    RastanGratonScheduledResult *result)
{
    RastanDcbIndex postBoss;

    /* $3498 owns the live post-motion source and allocates an extra-life
     * notice before the death wave, first explosion draw and $4520. */
    Rastan_DcbWrite(dcb, graton);
    result->extraLifeGranted = Rastan_AwardScore(
        ctx->scoreState,
        Rastan_GratonKillScoreUnits(),
        ctx->necklaceActive) != 0;
    if (ctx->scorePublished != NULL)
        ctx->scorePublished(result->extraLifeGranted, ctx->scorePublishedUser);

    /* $39E9: exact no-random-drop destruction conversion. */
    request_wave(
        dcb, 0x802Du, 0xFFFFu, 0xFF03u,
        &result->deathWaveRequested,
        &result->deathWaveSubmitted,
        ctx);

    graton->priority = 0u;
    graton->type = 0x0006u;
    graton->step1 = 0u;
    Rastan_DcbWrite(dcb, graton);

    {
        bool drawOk = submit_shape(
            dcb, queueSelector, 0x0075u, graton->x, graton->y, ctx, result) != 0;

        /* $4520 is progression, not renderer bookkeeping: attempt it even if
         * the portable draw queue reports a host-side failure. */
        postBoss = Rastan_PostBossDelaySpawn();
        result->postBossDcb = postBoss;
        if (postBoss == RASTAN_DCB_INVALID_INDEX)
            return RAST_GRATON_SCHEDULED_POST_BOSS_ALLOC_ERROR;
        if (!drawOk)
            return RAST_GRATON_SCHEDULED_DRAW_ERROR;
    }

    return RAST_GRATON_SCHEDULED_KILLED;
}

static RastanGratonScheduledStatus consume_boss_damage(
    RastanDcbIndex dcb,
    uint16_t queueSelector,
    RastanDcbView *graton,
    uint16_t collisionWord,
    RastanGratonSchedulerContext *ctx,
    RastanGratonScheduledResult *result)
{
    RastanGratonHitOutcome hit =
        Rastan_GratonApplyAcceptedDamage(graton, collisionWord);

    if (hit == GRATON_HIT_KILLED)
        return kill_graton(dcb, queueSelector, graton, ctx, result);

    if (hit == GRATON_HIT_SURVIVED)
    {
        /* DCB1 $EF81/$F348 store LIFE before the hurt wave. */
        Rastan_DcbWrite(dcb, graton);
        request_wave(
            dcb, 0x7024u, 0xC0C0u, 0x8001u,
            &result->nonlethalWaveRequested,
            &result->nonlethalWaveSubmitted,
            ctx);
    }
    return RAST_GRATON_SCHEDULED_UPDATED;
}

static RastanGratonScheduledStatus body_collision(
    RastanDcbIndex dcb,
    uint16_t queueSelector,
    RastanDcbView *graton,
    RastanGratonSchedulerContext *ctx,
    RastanGratonScheduledResult *result)
{
    uint16_t word;
    if (!evaluate_collision(
            dcb, graton,
            &kBodyCollisionTemplate,
            &g_rastanDisabledSecondaryCollision,
            graton->x, graton->y,
            ctx, result, &word))
        return RAST_GRATON_SCHEDULED_COLLISION_ERROR;
    return consume_boss_damage(dcb, queueSelector, graton, word, ctx, result);
}

static void update_ground_direction(
    RastanDcbView *graton,
    int16_t playerX,
    RastanGratonSchedulerContext *ctx)
{
    int32_t dx = (int32_t)(uint16_t)playerX - (uint16_t)graton->x;

    /* Exact shared resident helper $A276. */
    if (dx >= -48 && dx < 48)
        graton->face = (dx >= 0) ? 0x8000u : 0u;
    else
        graton->face = ((int16_t)graton->xtra1 < 0) ? 0u : 0x8000u;

    if ((next_rng(ctx) & 0x003Fu) == 0u)
    {
        if ((uint16_t)playerX >= (uint16_t)graton->x)
        {
            graton->xtra1 = 2u;
            graton->face = 0x8000u;
        }
        else
        {
            graton->xtra1 = (uint16_t)(int16_t)-2;
            graton->face = 0u;
        }
    }
}

static GratonUpperPlan upper_plan(uint16_t selector, uint16_t face)
{
    GratonUpperPlan plan;
    unsigned index;
    memset(&plan, 0, sizeof(plan));

    if ((selector & 1u) != 0u || selector > 16u)
        return plan;

    index = (unsigned)(selector >> 1);
    plan.count = 1u;
    plan.piece[0].shape = kUpperPrimary[index];
    if (kUpperSecondary[index] != 0u)
    {
        plan.count = 2u;
        plan.piece[1].dx = ((face & 0x8000u) != 0u) ? 25 : -25;
        plan.piece[1].shape = kUpperSecondary[index];
    }
    return plan;
}

static int render_composite(
    RastanDcbIndex dcb,
    uint16_t queueSelector,
    uint16_t baseShape,
    uint16_t upperSelector,
    const RastanDcbView *graton,
    RastanGratonSchedulerContext *ctx,
    RastanGratonScheduledResult *result)
{
    GratonUpperPlan plan;
    unsigned i;

    if (!submit_shape(
            dcb, queueSelector,
            shape_face(baseShape, graton->face),
            graton->x, graton->y,
            ctx, result))
        return 0;

    plan = upper_plan(upperSelector, graton->face);
    if (plan.count == 0u)
        return 0;

    for (i = 0; i < plan.count; ++i)
    {
        if (!submit_shape(
                dcb, queueSelector,
                shape_face(plan.piece[i].shape, graton->face),
                (int16_t)(graton->x + plan.piece[i].dx),
                (int16_t)(graton->y + plan.piece[i].dy),
                ctx, result))
            return 0;
    }
    return 1;
}

static int render_intro(
    RastanDcbIndex dcb,
    uint16_t queueSelector,
    uint16_t shape,
    const RastanDcbView *graton,
    RastanGratonSchedulerContext *ctx,
    RastanGratonScheduledResult *result)
{
    return submit_shape(
        dcb, queueSelector, shape_face(shape, graton->face),
        graton->x, graton->y, ctx, result);
}

static RastanGratonScheduledStatus action2_dispatch(
    RastanDcbIndex dcb,
    uint16_t queueSelector,
    RastanDcbView *graton,
    uint16_t baseShape,
    RastanGratonSchedulerContext *ctx,
    RastanGratonScheduledResult *result)
{
    unsigned guard = 0;

    while (guard++ < 3u)
    {
        switch (graton->action2)
        {
        case GRATON_ATTACK_SELECT: {
            RastanDcbView player;
            RastanGratonAttackChoice choice = GRATON_CHOICE_NONE;

            if (!read_player(&player))
                return RAST_GRATON_SCHEDULED_INVALID_STATE;
            /* $EFA9..$EFCC tests both modular distances before $EFCE
             * samples RNG. An out-of-range actor consumes only $EFEE's
             * long-cycle RNG, not a discarded close-thrust word. */
            if (Rastan_ModularAttackDistance(player.x, graton->x) < 50u &&
                Rastan_ModularAttackDistance(player.y, graton->y) < 50u &&
                (next_rng(ctx) & 0x0007u) == 0u) {
                choice = GRATON_CHOICE_THRUST;
            }
            else if ((next_rng(ctx) & 0x1730u) == 0u)
            {
                choice = GRATON_CHOICE_LONG_CYCLE;
            }

            if (choice == GRATON_CHOICE_THRUST)
            {
                graton->action1 = GRATON_ATTACK_STAND;
                graton->action2 = GRATON_HALBERD_THRUST;
                graton->step2 = 0u;
                baseShape = 0x0914u;
                continue; /* shipping falls directly into $EF17. */
            }

            if (choice == GRATON_CHOICE_LONG_CYCLE)
            {
                graton->action1 = GRATON_ATTACK_STAND;
                graton->action2 = GRATON_HALBERD_RAISE_CYCLE;
                graton->step2 = 0u;
                baseShape = 0x0914u;
                if ((uint16_t)player.x >= (uint16_t)graton->x)
                {
                    graton->xtra1 = 2u;
                    graton->face = 0x8000u;
                }
                else
                {
                    graton->xtra1 = (uint16_t)(int16_t)-2;
                    graton->face = 0u;
                }
                continue; /* shipping jumps directly to $EEE6. */
            }

            if (!render_composite(
                    dcb, queueSelector, baseShape, 0u,
                    graton, ctx, result))
                return RAST_GRATON_SCHEDULED_DRAW_ERROR;
            return RAST_GRATON_SCHEDULED_UPDATED;
        }

        case GRATON_HALBERD_THRUST: {
            uint16_t oldStep = graton->step2;
            uint16_t word;
            RastanGratonScheduledStatus status;
            const RastanCollisionSecondaryRecord *secondary;

            if (oldStep >= 9u)
            {
                graton->step2 = 0u;
                graton->action2 = GRATON_ATTACK_SELECT;
                graton->action1 = GRATON_PURSUE;
                if (!render_composite(
                        dcb, queueSelector, 0x0914u, 0u,
                        graton, ctx, result))
                    return RAST_GRATON_SCHEDULED_DRAW_ERROR;
                return RAST_GRATON_SCHEDULED_UPDATED;
            }

            secondary = ((graton->face & 0x8000u) != 0u)
                ? &kThrustSecondaryFace8000
                : &kThrustSecondaryFace0;
            if (!evaluate_collision(
                    dcb, graton, &kBodyCollisionTemplate, secondary,
                    graton->x, graton->y, ctx, result, &word))
                return RAST_GRATON_SCHEDULED_COLLISION_ERROR;
            status = consume_boss_damage(dcb, queueSelector, graton, word, ctx, result);
            if (status != RAST_GRATON_SCHEDULED_UPDATED)
                return status;

            graton->step2 = (uint16_t)(oldStep + 1u);
            if (!render_composite(
                    dcb, queueSelector, baseShape,
                    kThrustSelectors[oldStep], graton, ctx, result))
                return RAST_GRATON_SCHEDULED_DRAW_ERROR;
            return RAST_GRATON_SCHEDULED_UPDATED;
        }

        case GRATON_HALBERD_RAISE_CYCLE: {
            uint16_t oldStep = graton->step2;
            uint16_t masked;
            unsigned index;

            graton->step2 = (uint16_t)(oldStep + 1u);
            masked = (uint16_t)(oldStep & 0x003Eu);
            if (masked == 0x0024u)
            {
                graton->step2 = 0u;
                graton->action2 = GRATON_ATTACK_SELECT;
                graton->action1 = GRATON_PURSUE;
                if (!render_composite(
                        dcb, queueSelector, 0x0914u, 0u,
                        graton, ctx, result))
                    return RAST_GRATON_SCHEDULED_DRAW_ERROR;
                return RAST_GRATON_SCHEDULED_UPDATED;
            }

            index = (unsigned)(masked >> 1);
            if (index >= 18u)
                return RAST_GRATON_SCHEDULED_INVALID_STATE;
            if (!render_composite(
                    dcb, queueSelector, baseShape,
                    kLongSelectors[index], graton, ctx, result))
                return RAST_GRATON_SCHEDULED_DRAW_ERROR;
            return RAST_GRATON_SCHEDULED_UPDATED;
        }

        case GRATON_ATTACK_UNUSED_06:
            /* $EEDE entry 3 -> $EF14 -> immediate DODCBS continuation. */
            return RAST_GRATON_SCHEDULED_UPDATED;

        default:
            return RAST_GRATON_SCHEDULED_INVALID_STATE;
        }
    }

    return RAST_GRATON_SCHEDULED_INVALID_STATE;
}

static RastanGratonScheduledStatus pursue_after_motion(
    RastanDcbIndex dcb,
    uint16_t queueSelector,
    RastanDcbView *graton,
    RastanGratonSchedulerContext *ctx,
    RastanGratonScheduledResult *result)
{
    RastanGratonScheduledStatus status;
    RastanDcbView player;
    uint16_t oldStep;
    uint16_t baseShape;

    status = body_collision(dcb, queueSelector, graton, ctx, result);
    if (status != RAST_GRATON_SCHEDULED_UPDATED)
        return status;

    /* $A276 rereads absolute player X after the collision call. */
    if (!read_player(&player))
        return RAST_GRATON_SCHEDULED_INVALID_STATE;
    update_ground_direction(graton, player.x, ctx);

    oldStep = graton->step1;
    graton->step1 = (uint16_t)(oldStep + 1u);
    if (oldStep == 7u)
        graton->step1 = 0u;
    baseShape = kGroundShapes[oldStep & 7u];

    return action2_dispatch(
        dcb, queueSelector, graton, baseShape, ctx, result);
}

static void reverse_motion(RastanDcbView *graton)
{
    graton->xtra1 = (uint16_t)(-(int16_t)graton->xtra1);
    graton->face = ((int16_t)graton->xtra1 < 0) ? 0u : 0x8000u;
}

static int should_rare_leap(
    const RastanDcbView *graton,
    const RastanDcbView *player,
    RastanGratonSchedulerContext *ctx)
{
    if ((uint16_t)player->y >= 0x0140u)
        return 0;
    if ((uint16_t)graton->y < 0x0140u)
        return 0;
    if ((uint16_t)graton->x >= 0x0058u &&
        (uint16_t)graton->x < 0x0098u)
        return 0;
    return (next_rng(ctx) & 0x0F00u) == 0u;
}

static int validate_context(RastanGratonSchedulerContext *ctx)
{
    return ctx != NULL &&
           ctx->knives != NULL &&
           ctx->terrainOps != NULL &&
           ctx->terrainOps->surface368C != NULL &&
           ctx->queues != NULL &&
           ctx->groupBase128 != NULL &&
           ctx->rng != NULL &&
           ctx->prepareCollisionInput != NULL &&
           ctx->consumeCollisionResult != NULL &&
           ctx->scoreState != NULL;
}

static RastanGratonScheduledStatus process_knives(
    RastanDcbIndex dcb,
    uint16_t *queueSelector,
    RastanDcbView *graton,
    RastanGratonSchedulerContext *ctx,
    RastanGratonScheduledResult *result)
{
    RastanGratonKnifeSystem *knives = ctx->knives;
    uint16_t i;

    if (knives->countdown < 0)
        return RAST_GRATON_SCHEDULED_UPDATED;

    if (knives->countdown > 0)
    {
        --knives->countdown;
        if (knives->countdown != 0)
        {
            uint16_t rngWord[GRATON_KNIFE_COUNT];
            RastanGratonKnifeWarningDraw draws[GRATON_KNIFE_COUNT];
            Rastan_GratonTrackKnifeWarning(
                knives, ctx->rawDp6E, ctx->rawDp70);

            *queueSelector = 0u; /* $F3C5 STZ DP $42. */
            for (i = 0; i < GRATON_KNIFE_COUNT; ++i)
                rngWord[i] = next_rng(ctx);
            Rastan_GratonBuildWarningDraws(knives, rngWord, draws);

            for (i = 0; i < GRATON_KNIFE_COUNT; ++i)
            {
                if (!submit_shape(
                        dcb, 0u, draws[i].shape,
                        draws[i].x, draws[i].y, ctx, result))
                    return RAST_GRATON_SCHEDULED_DRAW_ERROR;
                ++result->warningKnifeDraws;
            }
            return RAST_GRATON_SCHEDULED_UPDATED;
        }

        /* $F38D..$F3A0, then fall directly into the active loop. */
        Rastan_GratonActivateKnifeSlots(knives);
    }

    *queueSelector = 0u; /* $F3F8 STZ DP $42. */

    for (i = 0; i < GRATON_KNIFE_COUNT; ++i)
    {
        int16_t oldX = knives->knife[i].x;
        int16_t oldY = knives->knife[i].y;
        int16_t dx = Rastan_GratonKnifeDxForSlot(
            knives, ctx->rawDp6E, i);
        uint16_t shape = Rastan_GratonKnifeShapeForSlot(
            knives, ctx->rawDp6E, i);

        knives->knife[i].x = (int16_t)(oldX + dx);
        knives->knife[i].y = (int16_t)(oldY + GRATON_KNIFE_FALL_DY);

        if (!submit_shape(dcb, 0u, shape, oldX, oldY, ctx, result))
            return RAST_GRATON_SCHEDULED_DRAW_ERROR;
        ++result->activeKnifeDraws;

        {
            uint16_t knifeWord;
            if (!evaluate_collision(
                    dcb, graton,
                    &kKnifeCollisionTemplate, &kKnifeSecondary,
                    oldX, oldY, ctx, result, &knifeWord))
                return RAST_GRATON_SCHEDULED_COLLISION_ERROR;
        }
    }

    if ((uint16_t)knives->knife[GRATON_KNIFE_COUNT - 1u].y >= 0x0180u)
    {
        knives->countdown = GRATON_KNIFE_PERIOD;
        for (i = 0; i < GRATON_KNIFE_COUNT; ++i)
            knives->knife[i].active = false;
    }

    return RAST_GRATON_SCHEDULED_UPDATED;
}

RastanGratonScheduledResult Rastan_GratonScheduledStep(
    RastanDcbIndex dcb,
    uint16_t drawQueueSelector,
    RastanGratonSchedulerContext *ctx)
{
    RastanGratonScheduledResult result =
        make_result(RAST_GRATON_SCHEDULED_UNSUPPORTED);
    RastanDcbView graton;
    RastanDcbView player;
    RastanGratonScheduledStatus status;
    uint16_t queueSelector = drawQueueSelector;
    unsigned guard = 0;

    if (!validate_context(ctx))
        return result;

    graton = Rastan_DcbRead(dcb);
    if (graton.type != GRATON_DCB_TYPE)
        return result;
    if (!Rastan_DrawSelectorIsLive(drawQueueSelector))
        return result;
    if (!Rastan_GratonHandlerForAction1(graton.action1, NULL) ||
        !Rastan_GratonHandlerForAction2(graton.action2, NULL))
        return result;

    if (!read_player(&player))
        return result;

    status = process_knives(
        dcb, &queueSelector, &graton, ctx, &result);
    if (status != RAST_GRATON_SCHEDULED_UPDATED)
    {
        result.status = status;
        return result;
    }

    /* Action1 handlers tail-jump into one another, so bounded redispatch is exact. */
    while (guard++ < 8u)
    {
        switch (graton.action1)
        {
        case GRATON_ATTACK_STAND:
            status = body_collision(dcb, queueSelector, &graton, ctx, &result);
            if (status != RAST_GRATON_SCHEDULED_UPDATED)
                goto done;
            status = action2_dispatch(
                dcb, queueSelector, &graton, 0x0914u,
                ctx, &result);
            goto done;

        case GRATON_PURSUE: {
            RastanTerrainProbeSetup setup =
                Rastan_GratonBuildTerrainProbe(&graton);
            RastanGroundClassResult ground =
                Rastan_ClassifyGroundA2C9(
                    Rastan_GroundSelectorFromXtra1(graton.xtra1),
                    &setup, ctx->terrainOps);

            if (ground.a == 1u)
            {
                if (should_rare_leap(&graton, &player, ctx))
                {
                    graton.action1 = GRATON_LEAP_UP;
                    graton.step1 = 0u;
                    continue;
                }
                graton.x = (int16_t)(graton.x + (int16_t)graton.xtra1);
                status = pursue_after_motion(
                    dcb, queueSelector, &graton, ctx, &result);
                goto done;
            }

            if (ground.a == 2u)
            {
                graton.action1 = GRATON_LEAP_UP;
                graton.step1 = 0u;
                continue;
            }
            if (ground.a == 3u)
            {
                graton.action1 = GRATON_FALL;
                graton.step1 = 0u;
                continue;
            }

            /* Released $EC8C-$ECAE: only classes 1, 2 and 3 branch away.
             * Class 4 falls through to reversal; $ECFD's hop entry is not
             * selected by this dispatch. Preserve that released behavior. */
            reverse_motion(&graton);
            status = pursue_after_motion(
                dcb, queueSelector, &graton, ctx, &result);
            goto done;
        }

        case GRATON_HOP_UP:
            if (graton.step1 >= 4u)
            {
                graton.action1 = GRATON_HOP_DOWN;
                graton.step1 = 0u;
                continue;
            }
            status = body_collision(dcb, queueSelector, &graton, ctx, &result);
            if (status != RAST_GRATON_SCHEDULED_UPDATED)
                goto done;
            Rastan_GratonAdvanceHopUp(&graton);
            graton.face = ((int16_t)graton.xtra1 < 0) ? 0u : 0x8000u;
            if (!render_composite(
                    dcb, queueSelector, 0x0916u, 0u,
                    &graton, ctx, &result))
                status = RAST_GRATON_SCHEDULED_DRAW_ERROR;
            else
                status = RAST_GRATON_SCHEDULED_UPDATED;
            goto done;

        case GRATON_HOP_DOWN:
            if (graton.step1 >= 4u)
            {
                graton.action1 = GRATON_PURSUE;
                graton.step1 = 0u;
                continue;
            }
            status = body_collision(dcb, queueSelector, &graton, ctx, &result);
            if (status != RAST_GRATON_SCHEDULED_UPDATED)
                goto done;
            Rastan_GratonAdvanceHopDown(&graton);
            if (!render_composite(
                    dcb, queueSelector, 0x0916u, 0u,
                    &graton, ctx, &result))
                status = RAST_GRATON_SCHEDULED_DRAW_ERROR;
            else
                status = RAST_GRATON_SCHEDULED_UPDATED;
            goto done;

        case GRATON_FALL: {
            RastanTerrainProbeSetup setup =
                Rastan_GratonBuildTerrainProbe(&graton);
            RastanTerrain368CResult ground =
                ctx->terrainOps->surface368C(
                    &setup, 0, 0, ctx->terrainOps->user);

            if (ground.carrySet)
            {
                /* $368C begins with LDA DP $52 / STA DP $0E.  $F2EC fixes
                 * DP $52 to $0020, so the landing raw-DP-$0E value is exactly
                 * 32 for this caller. */
                Rastan_GratonApplyFallGround(
                    &graton, true, setup.raw52);
                continue; /* $EE09 JMP $EC7A: same-tick pursue. */
            }

            status = body_collision(dcb, queueSelector, &graton, ctx, &result);
            if (status != RAST_GRATON_SCHEDULED_UPDATED)
                goto done;
            graton.y = (int16_t)(graton.y + 6);
            if (!render_composite(
                    dcb, queueSelector, 0x0916u, 0u,
                    &graton, ctx, &result))
                status = RAST_GRATON_SCHEDULED_DRAW_ERROR;
            else
                status = RAST_GRATON_SCHEDULED_UPDATED;
            goto done;
        }

        case GRATON_LEAP_UP: {
            uint16_t oldStep = graton.step1;
            static const int16_t kLeap[8] = {-15, -13, -12, -10, -8, -6, -3, -1};
            if (oldStep >= 8u)
            {
                graton.action1 = GRATON_PURSUE;
                graton.step1 = 0u;
                continue;
            }
            graton.step1 = (uint16_t)(oldStep + 1u);
            graton.y = (int16_t)(graton.y + kLeap[oldStep]);
            /* $EE42-$EE5C updates only Y; this leap is vertical. */
            graton.face = ((int16_t)graton.xtra1 < 0) ? 0u : 0x8000u;
            status = body_collision(dcb, queueSelector, &graton, ctx, &result);
            if (status != RAST_GRATON_SCHEDULED_UPDATED)
                goto done;
            if (!render_composite(
                    dcb, queueSelector, 0x0916u, 0u,
                    &graton, ctx, &result))
                status = RAST_GRATON_SCHEDULED_DRAW_ERROR;
            else
                status = RAST_GRATON_SCHEDULED_UPDATED;
            goto done;
        }

        case GRATON_INTRO:
            graton.step1 = (uint16_t)(graton.step1 + 1u);
            if (graton.step1 < 40u)
            {
                status = RAST_GRATON_SCHEDULED_UPDATED;
                goto done;
            }
            if (graton.step1 < 49u)
            {
                if (!render_intro(
                        dcb, queueSelector,
                        kIntroShapes[graton.step1 - 40u],
                        &graton, ctx, &result))
                    status = RAST_GRATON_SCHEDULED_DRAW_ERROR;
                else
                    status = RAST_GRATON_SCHEDULED_UPDATED;
                goto done;
            }
            graton.action1 = GRATON_PURSUE;
            graton.step1 = 0u;
            ctx->knives->countdown = GRATON_KNIFE_PERIOD;
            ctx->knives->centerX = (int16_t)(ctx->rawDp6E + 64);
            continue; /* same-tick $EEBA -> $EC7A. */

        default:
            status = RAST_GRATON_SCHEDULED_INVALID_STATE;
            goto done;
        }
    }

    status = RAST_GRATON_SCHEDULED_INVALID_STATE;

done:
    if (status != RAST_GRATON_SCHEDULED_UNSUPPORTED &&
        status != RAST_GRATON_SCHEDULED_KILLED &&
        status != RAST_GRATON_SCHEDULED_POST_BOSS_ALLOC_ERROR) {
        Rastan_DcbWrite(dcb, &graton);
    }
    result.status = status;
    return result;
}
