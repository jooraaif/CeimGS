/*
 CeimGS - Dragon runtime interface

 Types and declarations for dragon runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DRAGON_RUNTIME_H
#define RASTAN_DRAGON_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_dragon.h"

/* Unlike ordinary ground enemies, Dragon owns a separate overlay-private
 * moving pose and health pool. The master DCB is the dispatch anchor;
 * its allocation coordinates are not the moving boss's position. */
typedef struct RastanDragonPrivate
{
    int16_t x;                 /* $EC00 */
    int16_t y;                 /* $EC02 */
    uint16_t raw04;            /* $EC04, constructor seeds 30 */
    uint16_t face;             /* $EC06 */
    uint16_t action1;          /* $EC08 */
    uint16_t raw0A;            /* $EC0A */
    uint16_t raw0C;            /* $EC0C */
    uint16_t raw0E;            /* $EC0E */
    uint16_t renderSelector;   /* $EC10 */
    int16_t raw12;             /* $EC12, fire renderer seeds +8 */
    int16_t raw14;             /* $EC14, fire renderer seeds -64 */
    int16_t raw16;             /* $EC16, fire origin X copy */
    int16_t raw18;             /* $EC18, fire origin Y copy */
    uint16_t raw1A;            /* $EC1A, frozen fire-facing copy */
    uint16_t animStep;         /* $EC1C */
    uint16_t raw1E;            /* $EC1E */
    int16_t raw20;             /* $EC20 */
    int16_t raw22;             /* $EC22 */
    uint16_t raw24;            /* $EC24 */
    int16_t raw26;             /* $EC26 */
    int16_t breathCooldown;    /* $EC28 */
    int16_t fireOriginX;       /* $EC2A */
    int16_t fireOriginY;       /* $EC2C */
    uint16_t fireFace;         /* $EC2E */
    uint16_t fireGrowth;       /* $EC30 */
    uint16_t trajectoryFamily; /* $EC32 */
    uint16_t previousAction1;  /* $EC34 */
    uint16_t holdTimer;        /* $EC36 */
    uint16_t health;           /* $EC38, private 100-point pool */
    RastanDcbIndex masterDcb;  /* $EC3A */
} RastanDragonPrivate;


typedef enum RastanDragonHorizontalUpdate
{
    RAST_DRAGON_HORIZONTAL_AWAY = 0,
    RAST_DRAGON_HORIZONTAL_HOLD,
    RAST_DRAGON_HORIZONTAL_TOWARD
} RastanDragonHorizontalUpdate;

typedef struct RastanDragonStartFire
{
    int16_t spawnX;
    int16_t spawnY;
    uint16_t dcbType;
} RastanDragonStartFire;

typedef enum RastanDragonBreathResult
{
    RAST_DRAGON_BREATH_NONE = 0,
    RAST_DRAGON_BREATH_BLOCKED_DEATH,
    RAST_DRAGON_BREATH_BLOCKED_RANGE,
    RAST_DRAGON_BREATH_STARTED
} RastanDragonBreathResult;

typedef enum RastanDragonHitResult
{
    RAST_DRAGON_HIT_NONE = 0,
    RAST_DRAGON_HIT_SURVIVED,
    RAST_DRAGON_HIT_KILLED
} RastanDragonHitResult;

typedef struct RastanDragonDeathSpawn
{
    int16_t x;
    int16_t y;
    uint16_t timer2D19;
    uint16_t timer2D91;
} RastanDragonDeathSpawn;

enum
{
    RAST_DRAGON_CONSTRUCTOR_ADDR = 0xEC3C,
    RAST_DRAGON_DISPATCH_ADDR = 0xEC72,
    RAST_DRAGON_STATE_TABLE_ADDR = 0xEC7B,
    RAST_DRAGON_TRACK_IDLE_ADDR = 0xEC87,
    RAST_DRAGON_START_FIRE_ADDR = 0xED24,
    RAST_DRAGON_FIRE_ACTIVE_ADDR = 0xED55,
    RAST_DRAGON_FIRE_HOLD_ADDR = 0xED5D,
    RAST_DRAGON_RETURN_IDLE_ADDR = 0xED85,
    RAST_DRAGON_DEATH_ADDR = 0xEE0B,
    RAST_DRAGON_AIM_ADDR = 0xEF29,
    RAST_DRAGON_COMMON_COLLISION_ADDR = 0xEF8F,
    RAST_DRAGON_DAMAGE_ADDR = 0xF043,
    RAST_DRAGON_BREATH_HELPER_ADDR = 0xF7C3
};

RastanDcbIndex Rastan_DragonConstruct(
    RastanDragonPrivate *dragon,
    int16_t spawnX,
    int16_t incomingY);

uint16_t Rastan_DragonHandlerAddress(uint16_t action1);

uint16_t Rastan_DragonChooseAimSelector(
    int16_t facingNormalizedDx,
    int16_t vertical);

/* Exact $EF29 position-to-selector arithmetic, shared by every caller. */
uint16_t Rastan_DragonAimFromPlayer(
    const RastanDragonPrivate *dragon,
    int16_t playerX, int16_t playerY);

uint16_t Rastan_DragonTrajectoryFamily(
    uint16_t aimSelector,
    uint16_t previousAction1);


RastanDragonHorizontalUpdate Rastan_DragonTrackHorizontal(
    RastanDragonPrivate *dragon,
    int16_t playerX);

uint16_t Rastan_DragonAdvanceTrackAnimation(
    RastanDragonPrivate *dragon);

uint16_t Rastan_DragonAdvanceTrackAnimationToward(
    RastanDragonPrivate *dragon);

RastanDragonStartFire Rastan_DragonEnterStartFire(
    RastanDragonPrivate *dragon);

void Rastan_DragonEnterFireActive(
    RastanDragonPrivate *dragon);

bool Rastan_DragonAdvanceFireHold(
    RastanDragonPrivate *dragon,
    int16_t playerX);

bool Rastan_DragonAdvanceReturnIdle(
    RastanDragonPrivate *dragon,
    int16_t playerX,
    int16_t playerY);

void Rastan_DragonAdvanceDeathState(
    RastanDragonPrivate *dragon);

RastanDragonBreathResult Rastan_DragonTickBreathHelper(
    RastanDragonPrivate *dragon,
    int16_t playerX,
    int16_t playerY,
    uint16_t rngWord);

RastanDragonHitResult Rastan_DragonApplyIncomingPrimaryHit(
    RastanDragonPrivate *dragon,
    uint16_t collisionReturn);

RastanDragonHitResult Rastan_DragonApplyIncomingHit(
    RastanDragonPrivate *dragon,
    uint16_t collisionReturn);

RastanDragonDeathSpawn Rastan_DragonBeginDeath(
    RastanDragonPrivate *dragon);

uint16_t Rastan_DragonKillScoreUnits(void);

#endif
