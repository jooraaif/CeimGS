/*
 CeimGS - Serpent collision

 Native body and bite collision geometry and hit outcomes.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_snake_collision.h"

#include <string.h>

const RastanCollisionBodyRecord g_rastanSnakeBodyTemplate = {
    0, 0,
    -8, +8,
    -20, 0,
    8, 4
};

const RastanCollisionSecondaryRecord g_rastanSnakeAttackSecondary[2] = {
    { -16, +3, -20, -10, -16, -25 },
    {  -3,+16, -20, -10, +16, -25 }
};

static const RastanCollisionSecondaryRecord *secondary_for_attack(
    const RastanSnakeRawAttackRecord *raw)
{
    if (raw == 0)
        return &g_rastanDisabledSecondaryCollision;

    if (raw->word[0] == -16 && raw->word[1] == +3)
        return &g_rastanSnakeAttackSecondary[0];
    if (raw->word[0] == -3 && raw->word[1] == +16)
        return &g_rastanSnakeAttackSecondary[1];

    return &g_rastanDisabledSecondaryCollision;
}

RastanSnakeCollisionOutcome Rastan_SnakeEvaluateCollision(
    const RastanDcbView *snake,
    RastanSnakeCollisionPath path,
    const RastanSnakeRawAttackRecord *rawAttackRecord,
    int16_t playerX,
    int16_t playerY,
    RastanCollisionInput *input)
{
    RastanSnakeCollisionOutcome out;
    RastanCollisionBodyRecord body;
    const RastanCollisionSecondaryRecord *secondary;

    memset(&out, 0, sizeof(out));

    if (snake == 0 || input == 0 || snake->type != RAST_SNAKE_TYPE)
        return out;

    body = g_rastanSnakeBodyTemplate;
    body.originX = (uint16_t)snake->x;
    body.originY = (uint16_t)snake->y;

    secondary = (path == RAST_SNAKE_COLLISION_ATTACK)
        ? secondary_for_attack(rawAttackRecord)
        : &g_rastanDisabledSecondaryCollision;

    input->targetType = snake->type;
    input->targetTimer = snake->timer;

    out.resultWord = Rastan_EvaluateCollision(
        &body, secondary, input, &out.actions);

    if (path == RAST_SNAKE_COLLISION_BODY)
    {
        out.hitOutcome = Rastan_SnakeClassifyBodyHit(
            snake, playerX, playerY, out.resultWord);

        if (out.hitOutcome == RAST_SNAKE_HIT_KILLED_REWARD_3)
            out.scoreUnits = RAST_SNAKE_BODY_REWARD;
    }
    else
    {
        out.hitOutcome = Rastan_SnakeClassifyAttackHit(out.resultWord);
        if (out.hitOutcome == RAST_SNAKE_HIT_KILLED_REWARD_2)
            out.scoreUnits = RAST_SNAKE_ATTACK_REWARD;
    }

    return out;
}
