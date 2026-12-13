/*
 CeimGS - Dragon death sequence interface

 Types and declarations for dragon death sequence.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DRAGON_DEATH_SCHEDULER_H
#define RASTAN_DRAGON_DEATH_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_dragon_subordinates.h"

typedef uint16_t (*RastanDragonDeathRngFn)(void *user);

typedef bool (*RastanDragonDeathWaveFn)(
    RastanDcbIndex sourceDcb,
    uint16_t rawA,
    uint16_t rawX,
    uint16_t rawY,
    void *user);

typedef bool (*RastanDragonDeathDrawFn)(
    RastanDcbIndex effectDcb,
    uint16_t drawQueueSelector,
    RastanShapeId shape,
    int16_t x,
    int16_t y,
    void *user);

typedef void (*RastanDragonDeathFrameTailFn)(void *user);
typedef void (*RastanDragonDeathTraceFn)(uint16_t address, void *user);

typedef struct RastanDragonDeathSchedulerContext
{
    RastanDragonPrivate *dragon;

    /* Optional mirror shared with the master scheduler. DCB STEP2/STEP1 are
     * authoritative for $2D91/$2D19 and are copied into this mirror. */
    RastanDragonDeathRuntime *death;

    /* Raw resident DP $44. Only bit 0 is consumed by $F772..$F775. */
    uint16_t rawDp44;

    RastanDragonDeathRngFn rngNext;
    void *rngUser;

    /* Optional exact $03:01B1 bridge used by resident $39E9. */
    RastanDragonDeathWaveFn waveService;
    void *waveUser;

    /* $39E9 immediately submits shape $0075 at the converted effect pose. */
    RastanDragonDeathDrawFn draw;
    void *drawUser;

    /* All live/terminal paths tail-jump to resident $33F7. */
    RastanDragonDeathFrameTailFn frameTail;
    void *frameTailUser;

    RastanDragonDeathTraceFn trace;
    void *traceUser;
} RastanDragonDeathSchedulerContext;

typedef enum RastanDragonDeathScheduledStatus
{
    RAST_DRAGON_DEATH_SCHEDULED_UNSUPPORTED = 0,
    RAST_DRAGON_DEATH_SCHEDULED_UPDATED,
    RAST_DRAGON_DEATH_SCHEDULED_EFFECT_SPAWNED,
    RAST_DRAGON_DEATH_SCHEDULED_FINISHED,
    RAST_DRAGON_DEATH_SCHEDULED_DRAW_ERROR,
    RAST_DRAGON_DEATH_SCHEDULED_ALLOC_ERROR,
    RAST_DRAGON_DEATH_SCHEDULED_POST_BOSS_ALLOC_ERROR,
    RAST_DRAGON_DEATH_SCHEDULED_INVALID_STATE
} RastanDragonDeathScheduledStatus;

typedef struct RastanDragonDeathScheduledResult
{
    RastanDragonDeathScheduledStatus status;
    bool masterReleased;
    bool effectSpawned;
    bool effectWaveRequested;
    bool effectWaveSubmitted;
    bool effectDrawSubmitted;
    uint16_t rngCalls;
    int16_t effectX;
    int16_t effectY;
    RastanDcbIndex effectDcb;
    RastanDcbIndex postBossDcb;
} RastanDragonDeathScheduledResult;

RastanDragonDeathScheduledResult Rastan_DragonDeathScheduledStep(
    RastanDcbIndex dcb,
    uint16_t drawQueueSelector,
    RastanDragonDeathSchedulerContext *ctx);

#endif
