/*
 CeimGS - Goat Man and Skeleton dispatch interface

 Scheduler context, results and native actor update declarations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBSKEL_SCHEDULER_H
#define RASTAN_DCBSKEL_SCHEDULER_H
#include <stdbool.h>
#include <stdint.h>
#include "rastan_dcbskel_collision.h"
#include "rastan_dcbskel_terrain.h"

typedef uint16_t(*RastanDcbskelRngFn)(void*);
typedef bool(*RastanDcbskelCollisionInputFn)(RastanDcbIndex, const RastanDcbView*, RastanCollisionInput*, void*);
typedef void(*RastanDcbskelCollisionResultFn)(RastanDcbIndex, const RastanDcbView*, uint16_t, const RastanCollisionActions*, void*);
typedef void(*RastanDcbskelCompositeFn)(RastanDcbIndex, RastanShapeId, RastanShapeId, RastanShapeId, uint16_t, int16_t, int16_t, void*);
typedef void(*RastanDcbskelShapeFn)(RastanDcbIndex, RastanShapeId, int16_t, int16_t, uint16_t, void*);
typedef void(*RastanDcbskelSimpleFn)(RastanDcbIndex, void*);
typedef void(*RastanDcbskelKilledFn)(RastanDcbIndex, uint16_t, void*);

typedef struct RastanDcbskelSchedulerContext
{
 const RastanTerrainMemory *terrainMemory;
 int16_t playerX, playerY;
 RastanDcbskelRngFn rng;
 void*rngUser;
 RastanDcbskelCollisionInputFn prepareCollisionInput;
 void*collisionInputUser;
 RastanDcbskelCollisionResultFn consumeCollisionResult;
 void*collisionResultUser;
 RastanDcbskelCompositeFn submitComposite;
 void*compositeUser;
 RastanDcbskelShapeFn submitShape;
 void*shapeUser;
 RastanDcbskelSimpleFn nonlethalHit;
 void*nonlethalUser;
 RastanDcbskelKilledFn killed;
 void*killedUser;
 RastanDcbskelSimpleFn offscreen;
 void*offscreenUser;
 /* Optional new-attack admission for Goat and Skeleton; active attacks ignore it. */
 bool (*allowAttack)(RastanDcbIndex, const RastanDcbView*, void*);
 bool (*allowEarlyAttack)(RastanDcbIndex, const RastanDcbView*, void*);
 void *attackUser;
}RastanDcbskelSchedulerContext;

typedef enum RastanDcbskelScheduledResult
{
 RAST_DCBSKEL_UNSUPPORTED = 0, RAST_DCBSKEL_UPDATED, RAST_DCBSKEL_KILLED, RAST_DCBSKEL_OFFSCREEN
}RastanDcbskelScheduledResult;
RastanDcbskelScheduledResult Rastan_GoatScheduledStep(RastanDcbIndex, RastanDcbskelSchedulerContext*);
RastanDcbskelScheduledResult Rastan_SkeletonScheduledStep(RastanDcbIndex, RastanDcbskelSchedulerContext*);
#endif
