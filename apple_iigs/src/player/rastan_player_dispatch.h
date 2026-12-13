/*
 CeimGS - Player action dispatch interface

 Types and declarations for player action dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_DISPATCH_H
#define RASTAN_PLAYER_DISPATCH_H

#include <stdbool.h>
#include <stdint.h>

#define RASTAN_PLAYER_PRELUDE_ADDR       0x028B9Eu
#define RASTAN_PLAYER_ACTION_TABLE_ADDR  0x028C2Du
#define RASTAN_PLAYER_CAMERA_TAIL_ADDR   0x0294F9u

#define RASTAN_PLAYER_ACTION_COUNT 17u

#define RASTAN_INPUT_UP     0x0040u
#define RASTAN_INPUT_DOWN   0x0080u
#define RASTAN_INPUT_LEFT   0x4000u
#define RASTAN_INPUT_RIGHT  0x8000u

#define RASTAN_FACE_RIGHT   0x8000u

typedef enum RastanPlayerAction1
{
    RASTAN_PLAYER_STAND        = 0x00,
    RASTAN_PLAYER_START_WALK   = 0x02,
    RASTAN_PLAYER_WALK         = 0x04,
    RASTAN_PLAYER_CROUCH       = 0x06,
    RASTAN_PLAYER_FALL         = 0x08,
    RASTAN_PLAYER_JUMP_UP      = 0x0A,
    RASTAN_PLAYER_JUMP_DOWN    = 0x0C,
    RASTAN_PLAYER_HIGH_JUMP_UP = 0x0E,
    RASTAN_PLAYER_HIGH_JUMP_DN = 0x10,

    /* Retail-only meanings remain deliberately raw pending dedicated passes. */
    RASTAN_PLAYER_RAW_12       = 0x12,
    RASTAN_PLAYER_RAW_14       = 0x14,
    RASTAN_PLAYER_RAW_16       = 0x16,
    RASTAN_PLAYER_RAW_18       = 0x18,
    RASTAN_PLAYER_RAW_1A       = 0x1A,
    RASTAN_PLAYER_RAW_1C       = 0x1C,
    RASTAN_PLAYER_RAW_1E       = 0x1E,
    RASTAN_PLAYER_RAW_20       = 0x20
} RastanPlayerAction1;

/* Shipping retail thresholds at $02:8BBC/$8BE8. */
#define RASTAN_PADDLE_LOW_THRESHOLD   0x0020u
#define RASTAN_PADDLE_HIGH_THRESHOLD  0x0040u

typedef struct RastanPlayerPreludeState
{
    uint16_t paddleHorizontal; /* DP $1C */
    uint16_t paddleVertical;   /* DP $1E */
    uint16_t buttonStatus;     /* X returned by $02:9D2A -> $9D31 */

    uint16_t face;             /* player DCBFACE */
    uint16_t action1;          /* player DCBACT1 */
    uint16_t posX;
    uint16_t posY;

    int16_t rawA0;             /* external X delta */
    int16_t rawA2;             /* external Y delta */
    int16_t rawA4;             /* contact/support state */
    uint16_t rawA6;            /* contact/support Y anchor */

    int16_t rawA8;             /* special-weapon countdown */
    uint16_t weaponSelector;   /* player DCBXTRA1 at $2FE9 */
} RastanPlayerPreludeState;

typedef struct RastanPlayerPreludeResult
{
    uint16_t inputWord;        /* retail $9D2F */
    uint16_t buttonStatus;     /* retail $9D31 */
    uint16_t faceChangeWord;   /* retail $9D2D: 0 or $FFFF */
    uint16_t scrollType;       /* retail $2A33, always cleared here */

    uint16_t face;
    uint16_t posX;
    uint16_t posY;

    int16_t rawA0After;        /* cleared after action dispatch */
    int16_t rawA2After;
    int16_t rawA4After;

    int16_t rawA8;
    uint16_t weaponSelector;

    uint16_t action1;
    uint16_t actionHandlerOffset;
    bool actionDispatchValid;
} RastanPlayerPreludeResult;

/* Exact 16-word shipping dispatch table at RASTAN1 $02:8C2D. */
uint16_t Rastan_PlayerActionHandlerOffset(uint16_t action1);

/* Exact portable reconstruction of $02:8B9E..$02:8C2A around the state call. */
RastanPlayerPreludeResult Rastan_PlayerPrelude(
    const RastanPlayerPreludeState *state);

#endif
