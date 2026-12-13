/*
 CeimGS - Symplegades boss dispatch interface

 Types and declarations for symplegades boss dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SYMPLEGADES_SCHEDULER_H
#define RASTAN_SYMPLEGADES_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>
#include "rastan_symplegades_runtime.h"

typedef enum RastanSymCollisionKind
{
    RAST_SYM_COLLISION_BODY = 0,
    RAST_SYM_COLLISION_BOLT
} RastanSymCollisionKind;

typedef uint16_t (*RastanSymRngFn)(void *user);
typedef RastanSymRoamGroundResult (*RastanSymRoamTerrainFn)(
    RastanDcbIndex dcb, const RastanDcbView *boss, void *user);
typedef bool (*RastanSymFallGroundFn)(
    RastanDcbIndex dcb, const RastanDcbView *boss, int16_t *rawDp0E, void *user);
typedef uint16_t (*RastanSymCollisionFn)(
    RastanDcbIndex dcb, RastanSymCollisionKind kind, uint16_t boltIndex,
    RastanDcbView *target, const RastanSymRawWork *work, void *user);
typedef bool (*RastanSymDrawFn)(
    RastanDcbIndex dcb, uint16_t selector, uint16_t shape,
    int16_t x, int16_t y, void *user);
typedef void (*RastanSymHitEffectFn)(RastanDcbIndex dcb, void *user);
typedef void (*RastanSymKillFn)(RastanDcbIndex dcb, uint16_t scoreUnits, void *user);

typedef struct RastanSymplegadesSchedulerContext
{
    RastanSymBoltState *bolts;
    RastanSymRngFn rngNext;
    RastanSymRngFn rngCurrent; /* historical ABI; shipping visual selectors use DP44 */
    uint16_t frameCounter; /* original DP44, independent of RNG */
    void *rngUser;
    RastanSymRoamTerrainFn roamTerrain;
    void *roamTerrainUser;
    RastanSymFallGroundFn fallGround;
    void *fallGroundUser;
    RastanSymCollisionFn collision;
    void *collisionUser;
    RastanSymDrawFn draw;
    void *drawUser;
    RastanSymHitEffectFn hitEffect;
    void *hitEffectUser;
    RastanSymKillFn kill;
    void *killUser;
} RastanSymplegadesSchedulerContext;

typedef enum RastanSymScheduledStatus
{
    RAST_SYM_SCHEDULED_UNSUPPORTED = 0,
    RAST_SYM_SCHEDULED_UPDATED,
    RAST_SYM_SCHEDULED_KILLED,
    RAST_SYM_SCHEDULED_DRAW_ERROR,
    RAST_SYM_SCHEDULED_INVALID_STATE
} RastanSymScheduledStatus;

typedef struct RastanSymScheduledResult
{
    RastanSymScheduledStatus status;
    uint16_t bodyCollisions;
    uint16_t boltCollisions;
    uint16_t draws;
} RastanSymScheduledResult;

RastanSymScheduledResult Rastan_SymplegadesScheduledStep(
    RastanDcbIndex dcb, uint16_t selector,
    RastanSymplegadesSchedulerContext *ctx);

#endif

