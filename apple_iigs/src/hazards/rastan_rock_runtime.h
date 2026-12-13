/*
 CeimGS - Falling rock runtime interface

 Types and declarations for falling rock runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_ROCK_RUNTIME_H
#define RASTAN_ROCK_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_hazards.h"

typedef enum RastanRockStepResult
{
    RAST_ROCK_STEP_ALIVE = 0,
    RAST_ROCK_STEP_FREED
} RastanRockStepResult;

typedef void (*RastanRockEventHook)(void *ctx);

typedef struct RastanRockCollisionBox
{
    int16_t left;
    int16_t right;
    int16_t top;
    int16_t bottom;
    uint16_t raw0C;
    uint16_t raw0E;
} RastanRockCollisionBox;

enum
{
    RAST_ROCK_EMITTER_HANDLER = 0x6458,
    RAST_SCRIPTED_ROCK_HANDLER = 0x648F,
    RAST_ROCK_SCRIPT_COUNT = 11,
    RAST_ROCK_DAMAGE = 8
};

extern const RastanRockCollisionBox g_rastanRockCollisionBox;

/*
 * Controller-local type-$12 countdown phase.  Returns true only on the exact
 * update that reloads XTRA2 and must spawn a type-$14 child.
 */
bool Rastan_RockEmitterAdvance(RastanDcbView *parent);

/* Exact inherited fields copied by the type-$12 -> type-$14 spawn path. */
void Rastan_RockEmitterInitChild(
    const RastanDcbView *parent, RastanDcbView *child);

/* One exact type-$12 update. Returns the spawned child index or 0xFFFF. */
RastanDcbIndex Rastan_RockEmitterUpdate(RastanDcbIndex emitter);

/* Exact $6490 animation step, separated for scheduler-order fidelity. */
void Rastan_ScriptedRockAdvanceAnimation(RastanDcbView *rock);

/* Shape selected by the current (pre-increment) STEP1 at $6493/$64A3. */
RastanShapeId Rastan_ScriptedRockShape(const RastanDcbView *rock);

/*
 * Exact $64C6+ script/motion phase, excluding the earlier render/$3FC1 work.
 */
RastanRockStepResult Rastan_ScriptedRockAdvanceMotion(
    RastanDcbView *rock, RastanRockEventHook eventHook, void *eventCtx);

/*
 * One exact type-$14 controller update, excluding external render/collision.
 * The resident impact/event service is supplied as a hook and is invoked
 * inline so script decoding resumes in the same shipping update.
 */
RastanRockStepResult Rastan_ScriptedRockUpdate(
    RastanDcbView *rock, RastanRockEventHook eventHook, void *eventCtx);

/* Raw script-table runtime address for even Action1 $00..$14, else 0. */
uint16_t Rastan_RockScriptAddress(uint16_t action1);

#endif
