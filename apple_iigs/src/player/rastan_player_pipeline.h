/*
 CeimGS - Player frame pipeline interface

 Types and declarations for player frame pipeline.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_PIPELINE_H
#define RASTAN_PLAYER_PIPELINE_H

#include <stdint.h>

#include "dcb/rastan_dcb_runtime.h"
#include "rastan_fire_sword_snapshot.h"
#include "rastan_frame_shapes.h"
#include "rastan_player_move.h"
#include "rastan_scroll_copy.h"

/* Shipping RASTAN1 bank-$02 frame body: $0332..$0360 (Pass 47 / Pass 155). */
enum
{
    RASTAN_PLAYER_PIPELINE_PC = 0x0332,
    RASTAN_PLAYER_SCROLL_PATCH_PC = 0x0357,
    RASTAN_PLAYER_RESTORE_PC = 0x035D,
    RASTAN_PLAYER_SCROLL_CODE_MAX = 0x001C,
    RASTAN_PLAYER_SCROLL_COUNT = 15
};

typedef struct RastanPlayerPipelineState
{
    /* Retail mutable words/tables used by the $0335/$0350 dispatch sequence. */
    uint16_t scrollOffset; /* $02:2A31 */
    uint16_t scrollType;   /* $02:2A33, even byte offset */
    uint16_t offsetTable[RASTAN_PLAYER_SCROLL_COUNT]; /* $02:2A61 */
    uint16_t sizeTable[RASTAN_PLAYER_SCROLL_COUNT];   /* $02:2A7F */

    /* Models the self-patched low word at $02:0357. Retail clears it after JSL. */
    uint16_t patchedScrollTarget;
} RastanPlayerPipelineState;

typedef void (*RastanPlayerPipelineStageFn)(
    RastanPlayerPipelineState *state,
    void *user);

typedef void (*RastanPlayerPipelineScrollFn)(
    RastanPlayerPipelineState *state,
    uint16_t target,
    uint16_t size,
    void *user);

typedef struct RastanPlayerPipelineServices
{
    /* Pass311: Pass170 typed $02:8B9E..$94F8 player controller is mandatory. */
    RastanPlayerMoveState *playerMoveState;
    const RastanPlayerMoveServices *playerMoveServices;
    /* Historical ABI field. Rastan_PlayerPipelineRun() never calls it. */
    RastanPlayerPipelineStageFn moveRastan;          /* retired $02:8B9E host boundary */

    /* Pass171: typed $02:33BC snapshot is mandatory in the commercial executor. */
    RastanFireSwordSnapshotState *fireSwordSnapshotState;
    /* Historical ABI field. Rastan_PlayerPipelineRun() never calls it. */
    RastanPlayerPipelineStageFn snapshotFireSword;   /* retired host boundary */

    /* Pass172: typed $02:33F1 DODCBS scan is mandatory in the commercial executor.
     * The callback replaces only retail JMP ($3414,X) and receives the exact
     * current DCB even-byte offset, type, and drawQueueSelector=priority<<1. */
    RastanDcbDispatchFn dcbDispatch;
    void *dcbDispatchUser;
    /* Historical ABI field. Rastan_PlayerPipelineRun() never calls it. */
    RastanPlayerPipelineStageFn dispatchDcbs;        /* retired whole-stage boundary */

    /* Pass173: Pass157 typed $02:331B + $03:ECCD composition is mandatory
     * in the commercial executor. */
    RastanFrameShapesState *frameShapesState;
    /* Historical ABI fields. Rastan_PlayerPipelineRun() never calls them. */
    RastanPlayerPipelineStageFn drawDcbs;            /* retired $02:331B boundary */

    /* Pass160: retail $02:2A17 BACKGRND is exactly one-byte RTS.
     * The $034D call site is modeled inline as a no-op, not as a host service. */

    /* Pass174: Pass156 typed bank-$03 scroll/copy backend is mandatory in the
     * commercial executor. */
    RastanScrollCopyState *scrollCopyState;
    /* Historical ABI field. Rastan_PlayerPipelineRun() never calls it. */
    RastanPlayerPipelineScrollFn scrollCopy;         /* retired bank-$03 boundary */
    /* Pass173 historical ABI field; commercial executor never calls it. */
    RastanPlayerPipelineStageFn restore;             /* retired $03:ECCD boundary */
    void *user;
} RastanPlayerPipelineServices;

typedef enum RastanPlayerPipelineResult
{
    RASTAN_PLAYER_PIPELINE_OK = 0,
    RASTAN_PLAYER_PIPELINE_INVALID_ARGUMENT,
    RASTAN_PLAYER_PIPELINE_MISSING_SERVICE,
    RASTAN_PLAYER_PIPELINE_INVALID_SCROLL_TYPE,
    RASTAN_PLAYER_PIPELINE_SNAPSHOT_FAILED,
    RASTAN_PLAYER_PIPELINE_DRAW_FAILED,
    RASTAN_PLAYER_PIPELINE_SCROLL_COPY_FAILED,
    RASTAN_PLAYER_PIPELINE_RESTORE_FAILED,
    RASTAN_PLAYER_PIPELINE_MOVE_FAILED
} RastanPlayerPipelineResult;

/* Load the exact released initial OFFTABLE/SCRLSIZE state. */
void Rastan_PlayerPipelineInitRetailState(RastanPlayerPipelineState *state);

/* Fixed RASTAN2 target selected by the shipping $02:0371 table. Returns 0 if invalid. */
uint16_t Rastan_PlayerPipelineScrollTarget(uint16_t scrollType);

/*
 * Execute the released $02:0332..$0360 ordering.
 *
 * Important retail detail: the scroll target and SCROLOFF are selected before
 * the projectile/DCB/draw phase (followed by the shipped $2A17 RTS), but SCRLSIZE is indexed after that phase
 * from a freshly reloaded $2A33. This routine intentionally preserves that
 * asymmetry rather than normalizing the two lookups into one C dispatch.
 */
RastanPlayerPipelineResult Rastan_PlayerPipelineRun(
    RastanPlayerPipelineState *state,
    const RastanPlayerPipelineServices *services);

#endif
