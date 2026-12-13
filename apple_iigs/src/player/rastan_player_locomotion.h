/*
 CeimGS - Player locomotion interface

 Types and declarations for player locomotion.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_LOCOMOTION_H
#define RASTAN_PLAYER_LOCOMOTION_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_player_dispatch.h"
#include "mechanics/rastan_terrain_primitives.h"

#define RASTAN_PLAYER_START_WALK_ADDR    0x028D57u
#define RASTAN_PLAYER_WALK_ADDR          0x028DC3u
#define RASTAN_PLAYER_JUMP_LAUNCH_ADDR   0x028F4Fu
#define RASTAN_PLAYER_JUMP_UP_ADDR       0x028FA0u
#define RASTAN_PLAYER_JUMP_DOWN_ADDR     0x02901Bu
#define RASTAN_PLAYER_HIGH_JUMP_UP_ADDR  0x029161u
#define RASTAN_PLAYER_HIGH_JUMP_DN_ADDR  0x0291B4u

#define RASTAN_PLAYER_WALK_SPEED_FAST 4
#define RASTAN_PLAYER_WALK_SPEED_SLOW 2

typedef struct RastanPlayerWalkKernelInput
{
    uint16_t action1;          /* START_WALK or WALK */
    uint16_t step1;
    uint16_t inputWord;        /* retail $9D2F */
    uint16_t faceChangeWord;   /* retail $9D2D */
    uint16_t raw30D9;          /* raw retail flag word */
    uint16_t posX;
    uint16_t posY;
} RastanPlayerWalkKernelInput;

typedef struct RastanPlayerWalkKernelResult
{
    uint16_t action1;
    uint16_t step1;
    int16_t requestedDeltaX;
    int16_t appliedDeltaX;
    uint16_t posX;
    bool stoppedToStand;
    bool reenteredWalk;
} RastanPlayerWalkKernelResult;

/*
 * Exact motion/state kernel of retail START_WALK/WALK after their common
 * $8C4F/$8D0D/$8CD4 pre-gates have returned normally.
 *
 * The function includes the START_WALK -> WALK tail jump at step >= 14 and
 * therefore applies the WALK speed rule on that same update.  It deliberately
 * does not model the three common pre-gates themselves.
 */
RastanPlayerWalkKernelResult Rastan_PlayerWalkKernel(
    const RastanPlayerWalkKernelInput *input,
    const RastanTerrainMemory *memory);

typedef struct RastanPlayerJumpLaunchResult
{
    uint16_t action1;
    int16_t horizontalMomentum; /* retail $3151 */
} RastanPlayerJumpLaunchResult;

/* Exact $02:8F4F launch-state selection after its caller has entered it. */
RastanPlayerJumpLaunchResult Rastan_PlayerJumpLaunch8F4F(
    uint16_t inputWord,
    bool raw9CD2NonZero,
    uint16_t raw9D2E);

typedef struct RastanPlayerJumpKernelInput
{
    uint16_t action1;          /* $0A/$0C/$0E/$10 only */
    uint16_t step1;
    uint16_t posX;
    uint16_t posY;
    int16_t horizontalMomentum; /* retail $3151 */
} RastanPlayerJumpKernelInput;

typedef struct RastanPlayerJumpKernelResult
{
    uint16_t action1;
    uint16_t step1;
    uint16_t posX;
    uint16_t posY;

    int16_t requestedDeltaY;
    int16_t appliedDeltaY;
    int16_t requestedDeltaX;
    int16_t appliedDeltaX;
    int16_t horizontalMomentum;

    /* DOWN phases tail-jump into FALL when their table is exhausted. */
    bool delegatedToFall;
    /* UP phases tail-jump into the matching DOWN phase on the same update. */
    bool crossedApexThisUpdate;
} RastanPlayerJumpKernelResult;

/*
 * Exact retail jump motion kernel for source-compatible actions $0A..$10.
 * Common helper $8D0D is outside this kernel and must already have returned.
 * DOWN->FALL delegation is reported rather than executing the separate FALL
 * handler.  UP->DOWN delegation is executed because the target jump handler
 * is part of this same closed kernel family.
 */
RastanPlayerJumpKernelResult Rastan_PlayerJumpKernel(
    const RastanPlayerJumpKernelInput *input,
    const RastanTerrainMemory *memory);

#endif
