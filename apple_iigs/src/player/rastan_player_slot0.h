/*
 CeimGS - Player control block interface

 Types and declarations for player control block.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_SLOT0_H
#define RASTAN_PLAYER_SLOT0_H

#include <stdbool.h>
#include <stdint.h>

#include "dcb/rastan_dcb_runtime.h"
#include "rastan_draw_queue.h"

/*
 * Shipping $02:8B50..$8B5C.  These words are intentionally separate from the
 * player DCB: collision consumers observe the previous slot-0 publication
 * until $02:9586 refreshes the selected lanes late in DODCBS.
 */
typedef struct RastanPlayerOffenseState
{
    uint16_t damage;   /* $8B50 */
    uint16_t left;     /* $8B52 */
    uint16_t right;    /* $8B54 */
    uint16_t top;      /* $8B56 */
    uint16_t bottom;   /* $8B58 */
    uint16_t sparkX;   /* $8B5A */
    uint16_t sparkY;   /* $8B5C */
} RastanPlayerOffenseState;

typedef bool (*RastanPlayerSlot0WaveFn)(
    RastanDcbIndex sourceDcb,
    uint16_t rawA,
    uint16_t rawX,
    uint16_t rawY,
    void *user);

typedef struct RastanPlayerSlot0Context
{
    RastanDrawQueues *queues;
    const uint16_t *groupBase128; /* 128 words, shipping $03:FF63 runtime table */
    uint16_t virtualX;
    uint16_t virtualY;
    uint16_t rawScreenOffset2A31;

    RastanPlayerOffenseState *offense;

    /* Optional exact $03:01B1 side-effect bridge used by Fire Sword launch. */
    RastanPlayerSlot0WaveFn waveService;
    void *waveUser;
} RastanPlayerSlot0Context;

typedef enum RastanPlayerSlot0Status
{
    RAST_PLAYER_SLOT0_EXECUTED = 0,
    RAST_PLAYER_SLOT0_UNSUPPORTED,
    RAST_PLAYER_SLOT0_BAD_CONTEXT,
    RAST_PLAYER_SLOT0_DRAW_ERROR,
    RAST_PLAYER_SLOT0_ALLOC_ERROR
} RastanPlayerSlot0Status;

typedef struct RastanPlayerSlot0Result
{
    RastanPlayerSlot0Status status;
    uint16_t drawAttempts;
    uint16_t drawQueued;
    uint16_t drawClipped;
    bool fireSwordSpawned;
    RastanDcbIndex fireSwordDcb;
    bool waveServiceRequested;
    bool waveServiceSubmitted;
} RastanPlayerSlot0Result;

/* Exact released $02:958F 17-word Action1 renderer table. */
bool Rastan_PlayerSlot0HandlerForAction(
    uint16_t action1,
    uint16_t *handlerOut);

/*
 * Portable scheduled owner for released $02:9586 -> Action1 renderer ->
 * $02:33F7.  Only the permanent slot-zero type-$00 player DCB is accepted.
 *
 * Body/torso draws use the DODCBS-published selector.  Shipping $02:8221
 * explicitly executes STZ DP $42, therefore the equipped-weapon draw always
 * uses queue selector zero.
 */
RastanPlayerSlot0Result Rastan_PlayerSlot0ScheduledStep(
    RastanDcbIndex dcb,
    uint16_t drawQueueSelector,
    RastanPlayerSlot0Context *ctx);

#endif
