/*
 CeimGS - Dragon subordinate objects interface

 Types and declarations for dragon subordinate objects.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DRAGON_SUBORDINATES_H
#define RASTAN_DRAGON_SUBORDINATES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "rastan_dragon_runtime.h"

typedef struct RastanDragonRect4
{
    int16_t left;
    int16_t right;
    int16_t top;
    int16_t bottom;
} RastanDragonRect4;

typedef struct RastanDragonFireWork
{
    int16_t baseX;
    int16_t baseY;
    RastanDragonRect4 rect;
    uint16_t damage;
    uint16_t secondary;
} RastanDragonFireWork;

typedef struct RastanDragonFireCollisionWork
{
    int16_t baseX;
    int16_t baseY;
    int16_t left;
    int16_t right;
    int16_t top;
    int16_t bottom;
    uint16_t damage;
    uint16_t secondary;
} RastanDragonFireCollisionWork;

typedef struct RastanDragonFireRenderPiece
{
    uint16_t shape;
    int16_t xOffset;
    int16_t yOffset;
} RastanDragonFireRenderPiece;

typedef struct RastanDragonFireRenderPlan
{
    uint16_t descriptorAddress;
    uint16_t pieceCount;
    RastanDragonFireRenderPiece pieces[2];
} RastanDragonFireRenderPlan;

typedef enum RastanDragonFireUpdate
{
    RAST_DRAGON_FIRE_FRAME_ACTIVE = 0,
    RAST_DRAGON_FIRE_FINISHED,
    RAST_DRAGON_FIRE_FINISHED_ENTER_HOLD
} RastanDragonFireUpdate;

typedef struct RastanDragonDeathRuntime
{
    uint16_t releaseMasterTimer; /* shipping DCB $2D91, starts 30 */
    uint16_t lifeTimer;          /* shipping DCB $2D19, starts 40 */
} RastanDragonDeathRuntime;

typedef enum RastanDragonDeathUpdate
{
    RAST_DRAGON_DEATH_CONTINUE = 0,
    RAST_DRAGON_DEATH_RELEASE_MASTER,
    RAST_DRAGON_DEATH_SPAWN_EFFECT,
    RAST_DRAGON_DEATH_FINISHED
} RastanDragonDeathUpdate;

typedef struct RastanDragonDeathAdvance
{
    bool releaseMaster;
    bool spawnEffect;
    bool finished;
    uint16_t releaseMasterTimer;
    uint16_t lifeTimer;
} RastanDragonDeathAdvance;

enum
{
    RAST_DRAGON_FIRE_HANDLER_ADDR = 0xF290,
    RAST_DRAGON_FIRE_DRAW_HELPER_ADDR = 0xF22A,
    RAST_DRAGON_FIRE_COLLISION_ADDR = 0xF308,
    RAST_DRAGON_FIRE_RENDER_FAMILY_TABLE_ADDR = 0xF342,
    RAST_DRAGON_FIRE_COLLISION_FAMILY_TABLE_ADDR = 0xF5C4,
    RAST_DRAGON_FIRE_GROWTH_PTR_TABLE_ADDR = 0xF5D0,
    RAST_DRAGON_FIRE_GROWTH_RECTS_ADDR = 0xF63C,
    RAST_DRAGON_DEATH_HANDLER_ADDR = 0xF75C
};

/* Compatibility helper: family 0 raw rectangle table. */
const RastanDragonRect4 *Rastan_DragonFireGrowthRect(
    uint16_t growthCursor);

const RastanDragonRect4 *Rastan_DragonFireGrowthRectForFamily(
    uint16_t trajectoryFamily,
    uint16_t growthCursor);

const RastanDragonFireRenderPlan *Rastan_DragonFireRenderPlanForFrame(
    uint16_t trajectoryFamily,
    uint16_t growthCursor);

RastanDragonFireWork Rastan_DragonBuildFireWork(
    const RastanDragonPrivate *dragon);

RastanDragonFireCollisionWork Rastan_DragonBuildFireCollisionWork(
    const RastanDragonPrivate *dragon);

bool Rastan_DragonFireRenderPiecePosition(
    const RastanDragonPrivate *dragon,
    const RastanDragonFireRenderPiece *piece,
    uint16_t *shape,
    int16_t *x,
    int16_t *y);

RastanDragonFireUpdate Rastan_DragonAdvanceFire(
    RastanDragonPrivate *dragon);

void Rastan_DragonDeathInit(
    RastanDragonDeathRuntime *death);

/*
 * Exact $F75C timer order. Both words are decremented unconditionally as
 * 16-bit values. The master-release event does not preclude the same frame's
 * effect spawn; life expiry does preempt the alternating-bit effect branch.
 */
RastanDragonDeathAdvance Rastan_DragonDeathAdvanceExact(
    RastanDragonDeathRuntime *death,
    bool globalAlternatingBitSet);

/* Legacy lossy projection retained for older callers. New owner code uses
 * Rastan_DragonDeathAdvanceExact(). */
RastanDragonDeathUpdate Rastan_DragonDeathTick(
    RastanDragonDeathRuntime *death,
    bool globalAlternatingBitSet);

#endif
