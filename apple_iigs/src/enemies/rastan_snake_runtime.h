/*
 CeimGS - Serpent runtime interface

 Types and declarations for serpent runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SNAKE_RUNTIME_H
#define RASTAN_SNAKE_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"

#include "rastan_snake_actions.h"

typedef struct RastanSnakeMotionInputs
{
    /* Raw return registers from shipping terrain helper $A2C9. */
    uint16_t groundProbeA;
    uint16_t groundProbeY;

    /* Raw result of landing helper $368C used by Action1 $0A. */
    bool ledgeGroundCarrySet;
    int16_t rawDp0E;
} RastanSnakeMotionInputs;

typedef struct RastanSnakeProbeWork
{
    int16_t anchorX;
    int16_t anchorY;
    uint16_t face;
    int16_t raw50;
    int16_t raw52;
    int16_t raw54;
    int16_t raw56;
} RastanSnakeProbeWork;

typedef struct RastanSnakeRawAttackRecord
{
    int16_t word[6];
} RastanSnakeRawAttackRecord;

typedef enum RastanSnakeHitOutcome
{
    RAST_SNAKE_HIT_NONE = 0,
    RAST_SNAKE_HIT_KILLED_REWARD_3,
    RAST_SNAKE_HIT_KILLED_REWARD_2,
    RAST_SNAKE_HIT_OFFSCREEN_CLEANUP
} RastanSnakeHitOutcome;

typedef struct RastanSnakeAttackStep
{
    uint16_t shape;
    bool attackActive;
    bool collisionWindow;
    const RastanSnakeRawAttackRecord *collisionRecord;
} RastanSnakeAttackStep;

enum
{
    RAST_SNAKE_TYPE = 0x40,
    RAST_SNAKE_RAW_CLASS_FIELD = 0x0030,
    RAST_SNAKE_CONSTRUCTOR_ADDR = 0xEC00,
    RAST_SNAKE_HANDLER_ADDR = 0xEC40,
    RAST_SNAKE_BODY_HIT_ADDR = 0xEFEF,
    RAST_SNAKE_ATTACK_HIT_ADDR = 0xEF2E
};

RastanDcbIndex Rastan_SnakeConstruct(
    int16_t spawnX, int16_t spawnY, int16_t playerX);

uint16_t Rastan_SnakeHandlerAddress(uint16_t action1);
RastanSnakeProbeWork Rastan_SnakeBuildProbeWork(
    const RastanDcbView *snake);

/*
 * Execute one shipping Action1 update worth of controller-local motion.
 * Same-update JMP transitions are followed internally until the destination
 * state performs movement/probe work and returns to the draw path.
 */
void Rastan_SnakeAdvanceMotion(
    RastanDcbView *snake,
    const RastanSnakeMotionInputs *inputs);

/* The four airborne handlers call $EFEF before motion; false aborts
 * the remaining movement/draw tail. The historical motion-only API remains. */
typedef bool (*RastanSnakeAirborneBodyFn)(RastanDcbView *snake, void *user);
bool Rastan_SnakeAdvanceMotionChecked(
    RastanDcbView *snake,
    const RastanSnakeMotionInputs *inputs,
    RastanSnakeAirborneBodyFn beforeAirborne,
    void *user);

/* Exact six-frame ground travel cycle used by $ECCF. */
uint16_t Rastan_SnakeAdvanceTravelFrame(RastanDcbView *snake);

/* Shared native entry, after retail or optional host admission. */
void Rastan_SnakeBeginAttack(RastanDcbView *snake);

bool Rastan_SnakeTryBeginAttack(
    RastanDcbView *snake, int16_t playerX, int16_t playerY);

RastanSnakeAttackStep Rastan_SnakeAdvanceAttack(
    RastanDcbView *snake);

RastanSnakeHitOutcome Rastan_SnakeClassifyBodyHit(
    const RastanDcbView *snake,
    int16_t playerX, int16_t playerY,
    uint16_t collisionReturn);

RastanSnakeHitOutcome Rastan_SnakeClassifyAttackHit(
    uint16_t collisionReturn);

#endif
