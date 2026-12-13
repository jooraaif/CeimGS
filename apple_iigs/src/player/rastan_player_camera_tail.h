/*
 CeimGS - Player camera update tail interface

 Types and declarations for player camera update tail.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_CAMERA_TAIL_H
#define RASTAN_PLAYER_CAMERA_TAIL_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_integrity_checker.h"
#include "rastan_player_move.h"
#include "rastan_camera_scroll.h"
#include "rastan_camera_blockers.h"
#include "rastan_updateh_renderer.h"
#include "rastan_updatev_renderer.h"

typedef struct RastanPlayerCameraTailNoScrollState
{
    uint16_t oldPlayerX;
    uint16_t oldPlayerY;
    uint16_t virtualX;
    uint16_t virtualY;

    RastanIntegrityState *integrityState;
    RastanIntegrityReadWord integrityReadWord;
    void *integrityReadUser;

    RastanIntegrityStepResult lastIntegrityResult;
} RastanPlayerCameraTailNoScrollState;

/*
 * Pass250 bounded owner.  This preserves the original stationary contract:
 * current player coordinates must equal OLDRASTX/Y before Pass34 planning.
 */
bool Rastan_PlayerCameraTailRunNoScroll(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user);

/*
 * Pass254 bounded moving-player extension of the same proven Pass34/35 tail.
 * Player movement is accepted only when Rastan_CameraScrollPlan() itself
 * selects the no-edge/common-tail branch: no SCROLTYP write, no mutable-table
 * write and no UPDATEH/UPDATEV2/UPDATEV4 call.  Any edge-generating plan is
 * rejected rather than simulated.
 */
bool Rastan_PlayerCameraTailRunNoEdge(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user);


typedef struct RastanPlayerCameraTailVerticalState
{
    uint16_t oldPlayerX;
    uint16_t oldPlayerY;
    uint16_t virtualX;
    uint16_t virtualY;

    /* Pass36 final CHK* owner over commercial stage runtime memory. */
    const RastanTerrainMemory *terrainMemory;

    /* Pass259 restored $03:E712 UPDATEH owner. */
    uint16_t mapWidthBytes;
    RastanUpdateHReadWord24 updateHReadWord;
    RastanUpdateHWriteWord16 updateHWriteWord;
    void *updateHUser;

    RastanIntegrityState *integrityState;
    RastanIntegrityReadWord integrityReadWord;
    void *integrityReadUser;

    RastanCameraBlockers lastBlockers;
    RastanCameraPlan lastPlan;
    RastanUpdateHResult lastUpdateHResult;
    RastanIntegrityStepResult lastIntegrityResult;
} RastanPlayerCameraTailVerticalState;

/*
 * Pass260 bounded vertical camera-edge executor.  The edge is selected only by
 * the real Pass34 planner after Pass36 blocker reads.  This owner accepts the
 * cardinal UP/DOWN families only; horizontal UPDATEV and diagonal mixed-edge
 * plans remain separate frontiers and are rejected.
 *
 * On success it applies the exact Pass34 SCROLTYP/OFFTABLE/SCRLSIZE writes,
 * executes the single Pass259 UPDATEH edge call, commits OLDRAST/virtual state,
 * and runs the Pass35 integrity chunk.  Pass156 physical scroll-copy remains
 * in its retail later frame slot and is intentionally not executed here.
 */
bool Rastan_PlayerCameraTailRunVerticalEdge(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user);


typedef struct RastanPlayerCameraTailHorizontalState
{
    uint16_t oldPlayerX;
    uint16_t oldPlayerY;
    uint16_t virtualX;
    uint16_t virtualY;

    /* Pass36 final CHK* owner over commercial stage runtime memory. */
    const RastanTerrainMemory *terrainMemory;

    /* Pass261 restored $03:CCD1/$03:CFA9 UPDATEV4/UPDATEV2 owners. */
    uint16_t mapWidthBytes;
    RastanUpdateVReadWord24 updateVReadWord;
    RastanUpdateVWriteWord16 updateVWriteWord;
    void *updateVUser;

    RastanIntegrityState *integrityState;
    RastanIntegrityReadWord integrityReadWord;
    void *integrityReadUser;

    RastanCameraBlockers lastBlockers;
    RastanCameraPlan lastPlan;
    RastanUpdateVResult lastUpdateVResult;
    RastanIntegrityStepResult lastIntegrityResult;
} RastanPlayerCameraTailHorizontalState;

/*
 * Pass262 bounded cardinal horizontal camera-edge executor.  Pass36 blockers
 * and Pass34 must select RIGHT or LEFT naturally.  The resulting single
 * UPDATEV2/UPDATEV4 edge is executed through the Pass261 typed owner, then the
 * common OLDRAST/virtual commit and Pass35 integrity tail run.  Pass156 copy
 * remains in its later retail frame slot.
 */
bool Rastan_PlayerCameraTailRunHorizontalEdge(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user);


typedef struct RastanPlayerCameraTailDiagonalState
{
    uint16_t oldPlayerX;
    uint16_t oldPlayerY;
    uint16_t virtualX;
    uint16_t virtualY;

    /* Pass36 final CHK* owner over commercial stage runtime memory. */
    const RastanTerrainMemory *terrainMemory;

    /* Diagonal retail order is UPDATEH first, then UPDATEV2/UPDATEV4. */
    uint16_t mapWidthBytes;
    RastanUpdateHReadWord24 updateHReadWord;
    RastanUpdateHWriteWord16 updateHWriteWord;
    void *updateHUser;
    RastanUpdateVReadWord24 updateVReadWord;
    RastanUpdateVWriteWord16 updateVWriteWord;
    void *updateVUser;

    RastanIntegrityState *integrityState;
    RastanIntegrityReadWord integrityReadWord;
    void *integrityReadUser;

    RastanCameraBlockers lastBlockers;
    RastanCameraPlan lastPlan;
    RastanUpdateHResult lastUpdateHResult;
    RastanUpdateVResult lastUpdateVResult;
    RastanIntegrityStepResult lastIntegrityResult;
} RastanPlayerCameraTailDiagonalState;

/*
 * Pass263 bounded natural diagonal camera-edge executor.  Pass36 blockers and
 * Pass34 must select one of the four diagonal families without forcing either
 * SCROLTYP or a blocker result.  Retail executes UPDATEH first and then the
 * width-selected UPDATEV2/UPDATEV4 owner; only after both succeed is the
 * common OLDRAST/virtual commit and Pass35 integrity tail performed.
 */
bool Rastan_PlayerCameraTailRunDiagonalEdge(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user);


typedef struct RastanPlayerCameraTailCompleteState
{
    uint16_t oldPlayerX;
    uint16_t oldPlayerY;
    uint16_t virtualX;
    uint16_t virtualY;

    const RastanTerrainMemory *terrainMemory;

    uint16_t mapWidthBytes;
    RastanUpdateHReadWord24 updateHReadWord;
    RastanUpdateHWriteWord16 updateHWriteWord;
    void *updateHUser;
    RastanUpdateVReadWord24 updateVReadWord;
    RastanUpdateVWriteWord16 updateVWriteWord;
    void *updateVUser;

    RastanIntegrityState *integrityState;
    RastanIntegrityReadWord integrityReadWord;
    void *integrityReadUser;

    RastanCameraBlockers lastBlockers;
    RastanCameraPlan lastPlan;
    RastanUpdateHResult lastUpdateHResult;
    RastanUpdateVResult lastUpdateVResult;
    RastanIntegrityStepResult lastIntegrityResult;
    bool blockerReadPerformed;
    bool updateHPerformed;
    bool updateVPerformed;
} RastanPlayerCameraTailCompleteState;

/*
 * Pass264 complete Pass34 camera-tail composition.  The first planner pass is
 * side-effect free and is used only to determine whether retail reaches a
 * camera edge.  No-edge frames therefore retain the closed Pass254 behavior
 * without speculative CHK* reads.  When an edge is requested, the real Pass36
 * blocker owner is read, Pass34 is re-planned with those released-stage
 * results, and the resulting UPDATEH/UPDATEV2/UPDATEV4 calls are executed in
 * the exact order emitted by the planner.  The common OLDRAST/virtual commit
 * and one Pass35 integrity chunk occur only after all requested edge work
 * succeeds.
 */
bool Rastan_PlayerCameraTailRunComplete(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user);

#endif
