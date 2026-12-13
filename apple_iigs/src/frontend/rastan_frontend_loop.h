/*
 CeimGS - Frontend sequence control interface

 Types and declarations for frontend sequence control.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_FRONTEND_LOOP_H
#define RASTAN_FRONTEND_LOOP_H

#include <stdbool.h>
#include <stdint.h>

/* Released RASTAN1 bank-$02 topology owned by Pass60 / restored by Pass190. */
enum
{
    RAST_FRONTEND_REPEAT_PC = 0x00AB,
    RAST_FRONTEND_FIRST_BOOT_PC = 0x00C6,
    RAST_FRONTEND_SESSION_PC = 0x00E3,
    RAST_FRONTEND_WAIT_COUNT = 0x012C,

    RAST_FRONTEND_INPUT_JOYSTICK = 0x0000,
    RAST_FRONTEND_INPUT_KEYBOARD = 0x0002,
    RAST_FRONTEND_ONE_PLAYER = 0x0000,
    RAST_FRONTEND_TWO_PLAYER = 0x0001,

    RAST_FRONTEND_JOYSTICK_HANDLER = 0x9B7B,
    RAST_FRONTEND_KEYBOARD_HANDLER = 0x9B23
};

typedef enum RastanFrontendWaitRoute
{
    RAST_FRONTEND_WAIT_TIMEOUT_TITLE_STORY = 0,
    RAST_FRONTEND_WAIT_INPUT_SCOREBOARD = 1
} RastanFrontendWaitRoute;

typedef enum RastanFrontendMenuResult
{
    RAST_FRONTEND_MENU_WAIT = 0,
    RAST_FRONTEND_MENU_DEVICE_CHANGED,
    RAST_FRONTEND_MENU_START
} RastanFrontendMenuResult;

typedef struct RastanFrontendMenuInput
{
    bool keyboardPending;
    uint8_t keyboardByte;    /* Apple high-bit key byte. */
    uint16_t joystickWord;   /* final $2A9D observation; zero means no start. */
} RastanFrontendMenuInput;

typedef struct RastanFrontendState
{
    union { uint16_t c035; uint16_t rawE0C035; };
    uint16_t inputDeviceOffset; /* retail $2A25: 0 joystick, 2 keyboard */
    uint16_t playerMode;        /* retail $2A3B: 0 one player, 1 two players */
    union { uint16_t controlTarget; uint16_t patchedInputHandler; }; /* $9D2B */
    uint16_t dpC0;
    uint16_t nextPc;
} RastanFrontendState;

/* $00AB..$00B6 prelude: clear C035 bits $0018 before TITLE presentation. */
void Rastan_FrontendRepeatEntry(RastanFrontendState *state);

/* $00B9..$00C6 Carry contract after exact A=$012C wait. */
RastanFrontendWaitRoute Rastan_FrontendRouteAfterWait(bool carrySet);

/* Typed portable owner for the exact $03DC J/K and 1/2 selection policy. */
RastanFrontendMenuResult Rastan_FrontendApplyMenuInput(
    RastanFrontendState *state,
    const RastanFrontendMenuInput *input);

/* $00CC..$00D2 two-word table; invalid offsets are rejected host-safely. */
bool Rastan_FrontendPatchControlTarget(RastanFrontendState *state);

/* $00D5..$00DA: publish DP $C0=$FFFF and enter $00E3. */
void Rastan_FrontendPrepareSession(RastanFrontendState *state);

/* $00DD BRA $00AB after the session returns. */
void Rastan_FrontendSessionReturned(RastanFrontendState *state);

#endif
