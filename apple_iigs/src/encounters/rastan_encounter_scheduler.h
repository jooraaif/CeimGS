/*
 CeimGS - Encounter dispatch interface

 Types and declarations for encounter dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_ENCOUNTER_SCHEDULER_H
#define RASTAN_ENCOUNTER_SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_encounters.h"

enum
{
    RAST_ENCOUNTER_PROBE_PC = 0x3CF2u,
    RAST_ENCOUNTER_SCHEDULER_PC = 0x3DE7u,
    RAST_ENCOUNTER_POINTER_BASE = 0x3E27u,
    RAST_ENCOUNTER_TABLE_BASE = 0x3E41u
};

#define RAST_ENCOUNTER_ROW_LOOKUP_BASE UINT32_C(0xE1A000)
#define RAST_ENCOUNTER_FLAG_BASE       UINT32_C(0x063000)

typedef uint16_t (*RastanEncounterRngFn)(void *user);
typedef uint16_t (*RastanEncounterReadWord24Fn)(uint32_t address24, void *user);

typedef struct RastanEncounterSchedulerState
{
    union
    {
        uint16_t encounterCooldown; /* Pass 138: DP $66 successful-encounter retry cooldown */
        uint16_t dp66;              /* compatibility alias for pre-Pass-138 callers */
    };
    uint16_t dp68; /* raw gate; reset by session/cleanup paths, meaning retained raw */
} RastanEncounterSchedulerState;

typedef struct RastanEncounterFrame
{
    uint16_t playerX;         /* slot-0 $2E81 */
    uint16_t playerY;         /* slot-0 $2EF9 */
    uint16_t mapWidthBytes;   /* $2A29 */
    uint16_t mapHeightRows;   /* $2A2B; converted to pixels with <<5 */
    union
    {
        uint16_t activeDcbCount;   /* Pass 137: active DCB population, incl. player */
        uint16_t rawDcbCounter6C;  /* compatibility alias for pre-Pass-137 callers */
    };
} RastanEncounterFrame;

typedef struct RastanEncounterSpawn
{
    uint16_t encounterClass;
    uint16_t spawnX;
    uint16_t spawnY;
    uint16_t randomSlot; /* 0..15 selected by (RNG & $001E) >> 1 */
    RastanEncounterChoice choice;
} RastanEncounterSpawn;

typedef void (*RastanEncounterDispatchFn)(
    const RastanEncounterSpawn *spawn,
    void *user);

typedef struct RastanEncounterSchedulerContext
{
    RastanEncounterRngFn rng;
    RastanEncounterReadWord24Fn readWord24;
    RastanEncounterDispatchFn dispatch;
    void *user;
} RastanEncounterSchedulerContext;

typedef enum RastanEncounterStepResult
{
    RAST_ENCOUNTER_IDLE = 0,
    RAST_ENCOUNTER_GATED_DCB_COUNT,
    RAST_ENCOUNTER_GATED_RAW68,
    RAST_ENCOUNTER_NO_NEAR_CLASS,
    RAST_ENCOUNTER_DISPATCHED
} RastanEncounterStepResult;

/*
 * Exact state-level model of retail $02:3CF2.
 * On success it returns the low-six-bit encounter class and constructor X/Y.
 * The function deliberately preserves the shipping scan order and the <128
 * vertical-distance acceptance rule.  It consumes the same side-selection and
 * scan-direction RNG words as the commercial routine.
 */
bool Rastan_EncounterProbe(
    const RastanEncounterFrame *frame,
    const RastanEncounterSchedulerContext *context,
    uint16_t *encounterClass,
    uint16_t *spawnX,
    uint16_t *spawnY);

/*
 * Exact state-level model of retail $02:3DE7.
 * Individual enemy constructors remain external owners: this scheduler only
 * emits the selected already-known constructor target and spawn coordinates.
 */
RastanEncounterStepResult Rastan_EncounterSchedulerStep(
    RastanEncounterSchedulerState *state,
    const RastanEncounterFrame *frame,
    const RastanEncounterSchedulerContext *context,
    RastanEncounterSpawn *spawnOut);

#endif
