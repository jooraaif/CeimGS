/*
 CeimGS - Serpent collision interface

 Types and declarations for serpent collision.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SNAKE_COLLISION_H
#define RASTAN_SNAKE_COLLISION_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_snake_runtime.h"
#include "../mechanics/rastan_collision_runtime.h"

enum
{
    RAST_SNAKE_BODY_RECORD_ADDR = 0xF055,
    RAST_SNAKE_ATTACK_LEFT_ADDR = 0xEFA7,
    RAST_SNAKE_ATTACK_RIGHT_ADDR = 0xEFB3,
    RAST_SNAKE_BODY_REWARD = 3,
    RAST_SNAKE_ATTACK_REWARD = 2
};

extern const RastanCollisionBodyRecord g_rastanSnakeBodyTemplate;
extern const RastanCollisionSecondaryRecord g_rastanSnakeAttackSecondary[2];

typedef enum RastanSnakeCollisionPath
{
    RAST_SNAKE_COLLISION_BODY = 0,
    RAST_SNAKE_COLLISION_ATTACK
} RastanSnakeCollisionPath;

typedef struct RastanSnakeCollisionOutcome
{
    uint16_t resultWord;
    RastanCollisionActions actions;
    RastanSnakeHitOutcome hitOutcome;
    uint16_t scoreUnits;
} RastanSnakeCollisionOutcome;

RastanSnakeCollisionOutcome Rastan_SnakeEvaluateCollision(
    const RastanDcbView *snake,
    RastanSnakeCollisionPath path,
    const RastanSnakeRawAttackRecord *rawAttackRecord,
    int16_t playerX,
    int16_t playerY,
    RastanCollisionInput *input);

#endif
