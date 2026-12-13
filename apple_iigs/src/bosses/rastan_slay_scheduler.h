/*
 CeimGS - Slay boss dispatch interface

 Types and declarations for slay boss dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SLAY_SCHEDULER_H
#define RASTAN_SLAY_SCHEDULER_H
#include <stdbool.h>
#include <stdint.h>
#include "rastan_slay_runtime.h"

typedef enum RastanSlayCollisionKind
{
    RAST_SLAY_COLLISION_BODY = 0,
    RAST_SLAY_COLLISION_SWORD,
    RAST_SLAY_COLLISION_ORB
} RastanSlayCollisionKind;

typedef uint16_t (*RastanSlayRngFn)(void *user);
typedef bool (*RastanSlayGroundFn)(RastanDcbIndex dcb, const RastanDcbView *slay, int16_t *rawDp0E, void *user);
/* $3FC1 writes the current target timer; expose the scheduler-owned view
 * so the write survives its final DCB publication, including orb queries. */
typedef uint16_t (*RastanSlayCollisionFn)(RastanDcbIndex dcb, RastanSlayCollisionKind kind, RastanDcbView *slay, int16_t x, int16_t y, uint16_t substep, void *user);
typedef bool (*RastanSlayDrawFn)(RastanDcbIndex dcb, uint16_t queueSelector, uint16_t shapeOrSelector, int16_t x, int16_t y, uint16_t face, RastanSlayCollisionKind part, void *user);
typedef void (*RastanSlayHitEffectFn)(RastanDcbIndex dcb, void *user);
typedef void (*RastanSlayKillFn)(RastanDcbIndex dcb, uint16_t scoreUnits, void *user);

typedef struct RastanSlaySchedulerContext
{
    RastanSlayOrbSystem *orbs;
    RastanSlaySwoopTarget *swoopTarget;
    RastanSlayRngFn rng;
    void *rngUser;
    RastanSlayGroundFn ground;
    void *groundUser;
    RastanSlayCollisionFn collision;
    void *collisionUser;
    RastanSlayDrawFn draw;
    void *drawUser;
    RastanSlayHitEffectFn hitEffect;
    void *hitEffectUser;
    RastanSlayKillFn kill;
    void *killUser;
} RastanSlaySchedulerContext;

typedef enum RastanSlayScheduledStatus
{
    RAST_SLAY_SCHEDULED_UNSUPPORTED = 0,
    RAST_SLAY_SCHEDULED_UPDATED,
    RAST_SLAY_SCHEDULED_KILLED,
    RAST_SLAY_SCHEDULED_DRAW_ERROR,
    RAST_SLAY_SCHEDULED_COLLISION_ERROR,
    RAST_SLAY_SCHEDULED_INVALID_STATE
} RastanSlayScheduledStatus;

typedef struct RastanSlayScheduledResult
{
    RastanSlayScheduledStatus status;
    uint16_t orbDraws, orbCollisions, bodyCollisions, swordCollisions, bodyDraws;
} RastanSlayScheduledResult;

RastanSlayScheduledResult Rastan_SlayScheduledStep(RastanDcbIndex dcb, uint16_t drawQueueSelector, RastanSlaySchedulerContext *ctx);
#endif

