/*
 CeimGS - Serpent dispatch

 Coordinate native Serpent Lady actions and associated services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_snake_scheduler.h"
#include "rastan_resident_range.h"

#include <string.h>

static bool classify_ground(
    const RastanDcbView *snake,
    const RastanTerrainProbeOps *ops,
    RastanSnakeMotionInputs *input)
{
    RastanTerrainProbeSetup setup;
    RastanGroundClassResult g;

    if (ops == 0)
        return false;

    setup = Rastan_SnakeTerrainProbeSetup(snake);
    g = Rastan_ClassifyGroundA2C9(
        Rastan_SnakeTerrainSelector(snake), &setup, ops);

    input->groundProbeA = g.a;
    input->groundProbeY = g.y;
    return true;
}

static bool classify_landing(
    const RastanDcbView *snake,
    const RastanTerrainMemory *memory,
    RastanSnakeMotionInputs *input)
{
    RastanTerrainProbeSetup setup;
    RastanTerrain368CResult landing;

    if (memory == 0)
        return false;

    setup = Rastan_SnakeTerrainProbeSetup(snake);
    landing = Rastan_TerrainPrimitive368C(&setup, 0, 0, memory);

    input->ledgeGroundCarrySet = landing.carrySet;
    input->rawDp0E = 0; /* $EFBF STZ $52; $368C copies $52->$0E. */
    return true;
}

static bool prepare_motion_inputs(
    const RastanDcbView *snake,
    const RastanSnakeSchedulerContext *ctx,
    RastanSnakeMotionInputs *input)
{
    memset(input, 0, sizeof(*input));

    switch (snake->action1)
    {
    case RAST_SNAKE_GROUND_MOVE:
        return classify_ground(snake, ctx->terrainOps, input);

    case RAST_SNAKE_LEAP_FALL:
        if (snake->step1 >= 4u)
            return classify_ground(snake, ctx->terrainOps, input);
        return true;

    case RAST_SNAKE_LEDGE_FALL_START:
        if (snake->step1 >= 4u)
        {
            RastanDcbView landed = *snake;

            if (!classify_landing(snake, ctx->terrainMemory, input))
                return false;

            if (input->ledgeGroundCarrySet)
            {
                landed.action1 = RAST_SNAKE_GROUND_MOVE;
                landed.step1 = 0;
                landed.y = (int16_t)(
                    (((uint16_t)(landed.y + 4)) & 0xFFE0u) - 1u);
                if (!classify_ground(&landed, ctx->terrainOps, input))
                    return false;
            }
        }
        return true;

    case RAST_SNAKE_LEDGE_FALL: {
        RastanDcbView landed = *snake;

        if (!classify_landing(snake, ctx->terrainMemory, input))
            return false;

        if (input->ledgeGroundCarrySet)
        {
            landed.action1 = RAST_SNAKE_GROUND_MOVE;
            landed.step1 = 0;
            landed.y = (int16_t)(
                (((uint16_t)(landed.y + 4)) & 0xFFE0u) - 1u);
            if (!classify_ground(&landed, ctx->terrainOps, input))
                return false;
        }
        return true;
    }

    case RAST_SNAKE_STEP_SETTLE:
        if (snake->step1 >= 4u)
            return classify_ground(snake, ctx->terrainOps, input);
        return true;

    case RAST_SNAKE_COMBAT_DRAW:
    case RAST_SNAKE_LEAP_RISE:
    case RAST_SNAKE_STEP_UP:
    case RAST_SNAKE_ATTACK_CONTINUE:
        return true;

    default:
        return false;
    }
}

static bool prepare_collision(
    RastanDcbIndex dcb,
    const RastanDcbView *snake,
    RastanSnakeSchedulerContext *ctx,
    RastanCollisionInput *input)
{
    if (ctx->collisionSharedState != 0)
    {
        if (!Rastan_BuildCollisionInput(ctx->collisionSharedState, input))
            return false;
    }
    else
    {
        memset(input, 0, sizeof(*input));
        if (ctx->prepareCollisionInput == 0
            || !ctx->prepareCollisionInput(dcb, snake, input, ctx->collisionInputUser))
            return false;
    }
    input->fireSwordSnapshotState = ctx->fireSwordSnapshotState;
    return true;
}

static void consume_collision(
    RastanDcbIndex dcb,
    RastanSnakeCollisionPath path,
    const RastanDcbView *snake,
    const RastanSnakeCollisionOutcome *outcome,
    RastanSnakeSchedulerContext *ctx)
{
    if (ctx->consumeCollisionResult != 0)
    {
        ctx->consumeCollisionResult(
            dcb, path, snake, outcome, ctx->collisionResultUser);
    }
}

static RastanSnakeScheduledResult kill_snake(
    RastanDcbIndex dcb,
    RastanDcbView *snake,
    uint16_t scoreUnits,
    RastanSnakeSchedulerContext *ctx)
{
    /* $EF31/$F034 award before the death-only Y adjustment. */
    Rastan_DcbWrite(dcb, snake);
    if (ctx->awardScore != 0)
        ctx->awardScore(dcb, scoreUnits, ctx->scoreUser);

    /* Both paths subtract $10 from POSY before $397C. */
    snake->y = (int16_t)(snake->y - 0x10);
    Rastan_DcbWrite(dcb, snake);

    if (ctx->killed != 0)
        ctx->killed(dcb, scoreUnits, ctx->killedUser);

    return RAST_SNAKE_SCHEDULED_KILLED;
}

typedef struct SnakeBodyCheck
{
    RastanDcbIndex dcb;
    RastanSnakeSchedulerContext *ctx;
    RastanSnakeScheduledResult result;
    bool checked;
} SnakeBodyCheck;

static bool check_body(RastanDcbView *snake, void *user)
{
    SnakeBodyCheck *b = user;
    RastanSnakeSchedulerContext *ctx = b->ctx;
    RastanCollisionInput input;
    RastanSnakeCollisionOutcome collision;
    b->checked = true;

    /* $EFEF rejects outside the native window before collision. */
    if (Rastan_SnakeClassifyBodyHit(snake, ctx->playerX, ctx->playerY, 0u)
            == RAST_SNAKE_HIT_OFFSCREEN_CLEANUP) {
        Rastan_DcbWrite(b->dcb, snake);
        if (ctx->offscreen != 0)
            ctx->offscreen(b->dcb, ctx->offscreenUser);
        b->result = RAST_SNAKE_SCHEDULED_OFFSCREEN;
        return false;
    }

    if (prepare_collision(b->dcb, snake, ctx, &input))
    {
        collision = Rastan_SnakeEvaluateCollision(
            snake, RAST_SNAKE_COLLISION_BODY, 0,
            ctx->playerX, ctx->playerY, &input);
        Rastan_CollisionImportTargetWrites(b->dcb, snake, &collision.actions);
        consume_collision(b->dcb, RAST_SNAKE_COLLISION_BODY,
            snake, &collision, ctx);
        if (collision.hitOutcome == RAST_SNAKE_HIT_KILLED_REWARD_3)
        {
            b->result = kill_snake(b->dcb, snake, collision.scoreUnits, ctx);
            return false;
        }
    }
    return true;
}

/* $EC56 and $ECCF call the resident $A276 direction owner after $EFEF.
 * Airborne direct draws do not consume this RNG word. */
static void update_ground_direction(
    RastanDcbView *snake, RastanSnakeSchedulerContext *ctx)
{
    int32_t dx = (int32_t)(uint16_t)ctx->playerX - (uint16_t)snake->x;
    if (dx >= -48 && dx < 48)
        snake->face = dx >= 0 ? 0x8000u : 0u;
    else
        snake->face = (int16_t)snake->xtra1 < 0 ? 0u : 0x8000u;
    if (ctx->rng != 0 && (ctx->rng(ctx->rngUser) & 0x003Fu) == 0u)
    {
        snake->xtra1 = dx >= 0 ? 2u : 0xFFFEu;
        snake->face = dx >= 0 ? 0x8000u : 0u;
    }
}

RastanSnakeScheduledResult Rastan_SnakeScheduledStep(
    RastanDcbIndex dcb,
    RastanSnakeSchedulerContext *ctx)
{
    RastanDcbView snake;
    RastanSnakeMotionInputs motion;
    RastanSnakeAttackStep attack;
    RastanCollisionInput collisionInput;
    RastanSnakeCollisionOutcome collision;
    RastanShapeId shape = 0x0D00u;
    SnakeBodyCheck body;
    bool groundPath;

    if (ctx == 0)
        return RAST_SNAKE_SCHEDULED_UNSUPPORTED;

    snake = Rastan_DcbRead(dcb);
    if (snake.type != RAST_SNAKE_TYPE)
        return RAST_SNAKE_SCHEDULED_UNSUPPORTED;

    body.dcb = dcb;
    body.ctx = ctx;
    body.checked = false;
    body.result = RAST_SNAKE_SCHEDULED_UPDATED;

    if (snake.action1 != RAST_SNAKE_COMBAT_DRAW &&
        snake.action1 != RAST_SNAKE_ATTACK_CONTINUE) {
        if (!prepare_motion_inputs(&snake, ctx, &motion))
            return RAST_SNAKE_SCHEDULED_UNSUPPORTED;

        /* $ED0E/$ED67/$EDB2/$EE12 call $EFEF before airborne motion.
         * $EE64/$EEAA and the ground path call it after motion. */
        if (!Rastan_SnakeAdvanceMotionChecked(
                &snake, &motion, check_body, &body))
            return body.result;
    }

    /* $EF20 is the separate attack continuation entry. */
    if (!body.checked && snake.action1 != RAST_SNAKE_ATTACK_CONTINUE &&
        !check_body(&snake, &body))
        return body.result;

    groundPath = snake.action1 == RAST_SNAKE_GROUND_MOVE ||
                 snake.action1 == RAST_SNAKE_COMBAT_DRAW;
    if (groundPath)
    {
        update_ground_direction(&snake, ctx);
        if (snake.action1 == RAST_SNAKE_GROUND_MOVE)
            shape = Rastan_SnakeAdvanceTravelFrame(&snake);
        if (snake.action2 == 0u)
        {
            /* The optional policy selects admission only. Retail still
             * calls its unchanged native range/entry owner with NULL hooks. */
            if (ctx->allowAttack == 0 && ctx->allowEarlyAttack == 0)
                (void)Rastan_SnakeTryBeginAttack(&snake, ctx->playerX, ctx->playerY);
            else if (Rastan_ModularAttackDistance(ctx->playerX, snake.x) < 20u &&
                    Rastan_ModularAttackDistance(ctx->playerY, snake.y) < 50u) {
                if (!ctx->allowAttack || ctx->allowAttack(dcb, &snake, ctx->attackUser))
                    (void)Rastan_SnakeTryBeginAttack(&snake, ctx->playerX, ctx->playerY);
            }
            else if (ctx->allowEarlyAttack && ctx->allowEarlyAttack(dcb, &snake, ctx->attackUser))
                Rastan_SnakeBeginAttack(&snake);
        }
    }

    /* $ED46/$ED91/$EDDA/$EE26/$EE6D/$EEB3 jump straight to
     * $EF7D. Do not enter $EEBE while airborne: doing so loses the
     * movement state and can leave the Snake suspended above terrain. */
    if ((groundPath || snake.action1 == RAST_SNAKE_ATTACK_CONTINUE) &&
        snake.action2 != 0u) {
        uint16_t oldStep = snake.step2;
        attack = Rastan_SnakeAdvanceAttack(&snake);
        shape = (RastanShapeId)attack.shape;

        if (attack.collisionWindow
            && prepare_collision(dcb, &snake, ctx, &collisionInput)) {
            collision = Rastan_SnakeEvaluateCollision(
                &snake, RAST_SNAKE_COLLISION_ATTACK,
                attack.collisionRecord, ctx->playerX, ctx->playerY,
                &collisionInput);

            Rastan_CollisionImportTargetWrites(dcb, &snake, &collision.actions);
            consume_collision(dcb, RAST_SNAKE_COLLISION_ATTACK,
                &snake, &collision, ctx);

            if (collision.hitOutcome == RAST_SNAKE_HIT_KILLED_REWARD_2)
            {
                /* $EF2E precedes the increment at $EF1D. */
                snake.step2 = oldStep;
                return kill_snake(dcb, &snake, collision.scoreUnits, ctx);
            }
        }
    }

    Rastan_DcbWrite(dcb, &snake);

    /* $EF82 ORA FACE,X precedes the $34F1 submit. */
    if (ctx->submitShape != 0)
        ctx->submitShape((RastanShapeId)(shape | snake.face),
            snake.x, snake.y, ctx->shapeUser);

    return RAST_SNAKE_SCHEDULED_UPDATED;
}
