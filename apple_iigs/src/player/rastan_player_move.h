/*
 CeimGS - Player movement interface

 Types and declarations for player movement.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_MOVE_H
#define RASTAN_PLAYER_MOVE_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_player_action2.h"
#include "rastan_player_dispatch.h"
#include "rastan_player_ground.h"
#include "rastan_player_retail_states.h"
#include "rastan_player_state_gates.h"

#define RASTAN_PLAYER_MOVE_ADDR 0x028B9Eu
#define RASTAN_PLAYER_MOVE_CAMERA_TAIL_ADDR 0x0294F9u
#define RASTAN_PLAYER_MOVE_SCROLL_COUNT 15u

typedef struct RastanPlayerMoveInputSample
{
    uint16_t paddleHorizontal;
    uint16_t paddleVertical;
    uint16_t buttonStatus;
} RastanPlayerMoveInputSample;

/* Typed working copy of the player controller's original DCB and scratch
 * words. ACT1/STEP1 track the locomotion sequence; ACT2/STEP2 track the
 * attack sequence. Their state transitions need not finish together.
 * Raw-address names preserve fields whose complete roles are not settled. */
typedef struct RastanPlayerMoveState
{
    uint16_t paddleHorizontal;
    uint16_t paddleVertical;
    uint16_t buttonStatus;
    uint16_t inputWord;
    uint16_t faceChangeWord;
    uint16_t raw9D2E;

    uint16_t face;
    uint16_t action1;
    uint16_t action2;
    uint16_t step1;
    uint16_t step2;
    uint16_t posX;
    uint16_t posY;
    uint16_t life;
    int16_t horizontalMomentum;

    int16_t rawA0;
    int16_t rawA2;
    int16_t rawA4;
    uint16_t rawA6;
    int16_t rawA8;
    uint16_t weaponSelector;

    uint16_t raw30D9;
    uint16_t raw44;
    uint16_t raw48;
    uint16_t saved31C9;
    int16_t ringState45E7;

    uint16_t raw8B52;
    uint16_t raw8B54;
    uint16_t scrollType;
} RastanPlayerMoveState;

typedef void (*RastanPlayerMoveSampleInputFn)(
    RastanPlayerMoveInputSample *sample,
    void *user);

typedef void (*RastanPlayerMoveRawServiceFn)(
    uint16_t a,
    uint16_t x,
    uint16_t y,
    void *user);

typedef void (*RastanPlayerMoveFixedActivationFn)(void *user);

typedef bool (*RastanPlayerMoveCameraTailFn)(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user);

typedef struct RastanPlayerMoveServices
{
    const RastanTerrainMemory *terrain;
    RastanPlayerMoveSampleInputFn sampleInput; /* $02:9D2A + paddle sample result */
    RastanPlayerMoveRawServiceFn service0087;  /* closed raw service ABI */
    RastanPlayerMoveRawServiceFn service01B1; /* closed raw service ABI */
    RastanPlayerMoveFixedActivationFn fixedActivation; /* $02:487D */
    RastanPlayerMoveCameraTailFn cameraTail;   /* $02:94F9 -> $03:C867 */
    void *user;
} RastanPlayerMoveServices;

typedef enum RastanPlayerMoveResult
{
    RASTAN_PLAYER_MOVE_OK = 0,
    RASTAN_PLAYER_MOVE_INVALID_ARGUMENT,
    RASTAN_PLAYER_MOVE_MISSING_SERVICE,
    RASTAN_PLAYER_MOVE_UNSUPPORTED_ACTION,
    RASTAN_PLAYER_MOVE_UNSUPPORTED_ACTION2,
    RASTAN_PLAYER_MOVE_TRANSITION_LIMIT,
    RASTAN_PLAYER_MOVE_CAMERA_FAILED
} RastanPlayerMoveResult;

/*
 * Exact portable owner of retail RASTAN1 $02:8B9E..$02:94F8.
 * The already-closed bank-$03 camera/integrity tail remains a typed service at
 * $02:94F9.  All required services are validated before the first retail side
 * effect so MISSING_SERVICE is a safe pre-execution compatibility condition.
 */
RastanPlayerMoveResult Rastan_PlayerMoveStep(
    RastanPlayerMoveState *state,
    const RastanPlayerMoveServices *services,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT]);

#endif
