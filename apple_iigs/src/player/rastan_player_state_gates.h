/*
 CeimGS - Player state gates interface

 Types and declarations for player state gates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_STATE_GATES_H
#define RASTAN_PLAYER_STATE_GATES_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_player_ground.h"
#include "rastan_player_aux_terrain.h"
#include "rastan_player_locomotion.h"

#define RASTAN_PLAYER_GATE_8C4F_ADDR 0x028C4Fu
#define RASTAN_PLAYER_GATE_8CD4_ADDR 0x028CD4u
#define RASTAN_PLAYER_GATE_8D0D_ADDR 0x028D0Du
#define RASTAN_PLAYER_RAW1A_MID_ADDR 0x029453u

typedef enum RastanPlayerGateDisposition
{
    RASTAN_PLAYER_GATE_CONTINUE = 0,
    RASTAN_PLAYER_GATE_DELEGATE_FALL,
    RASTAN_PLAYER_GATE_DELEGATE_RAW_12,
    RASTAN_PLAYER_GATE_DELEGATE_RAW_14,
    RASTAN_PLAYER_GATE_DELEGATE_RAW_16,
    RASTAN_PLAYER_GATE_DELEGATE_CROUCH,
    RASTAN_PLAYER_GATE_DELEGATE_JUMP_LAUNCH,
    RASTAN_PLAYER_GATE_DELEGATE_RAW_1A_MID
} RastanPlayerGateDisposition;

typedef struct RastanPlayerGate8C4FInput
{
    uint16_t posX;
    uint16_t posY;
    int16_t rawA4;
    uint16_t raw44;
} RastanPlayerGate8C4FInput;

typedef struct RastanPlayerGate8C4FResult
{
    RastanPlayerGateDisposition disposition;
    RastanPlayerGroundProbeResult ground;
    uint16_t action1;
    uint16_t step1;
    uint16_t posY;
    uint16_t saved31C9;
    bool requestRaw487D;
    bool requestService0087_1000_FFFF_FF00;
} RastanPlayerGate8C4FResult;

/* Exact control routing of retail common helper $02:8C4F. */
RastanPlayerGate8C4FResult Rastan_PlayerGate8C4F(
    const RastanPlayerGate8C4FInput *input,
    const RastanTerrainMemory *memory);

typedef struct RastanPlayerGate8CD4Input
{
    uint16_t buttonStatus; /* retail $9D31; V/bit14 is consumed */
    uint16_t inputWord;    /* retail $9D2F */
    uint16_t raw9D2E;
    uint16_t action2;
    uint16_t step1;
    uint16_t posX;
    uint16_t posY;
} RastanPlayerGate8CD4Input;

typedef struct RastanPlayerGate8CD4Result
{
    RastanPlayerGateDisposition disposition;
    uint16_t action1;
    uint16_t action2;
    uint16_t step1;
    int16_t horizontalMomentum;
    uint16_t aux0400Word;
    bool requestService01B1_5024_C0C0_9000;
} RastanPlayerGate8CD4Result;

/* Exact routing of retail helper $02:8CD4, including $8F4F launch selection. */
RastanPlayerGate8CD4Result Rastan_PlayerGate8CD4(
    const RastanPlayerGate8CD4Input *input,
    const RastanTerrainMemory *memory);

typedef struct RastanPlayerGate8D0DInput
{
    uint16_t posX;
    uint16_t posY;
    uint16_t raw44;
    uint16_t saved31C9;
    uint16_t action1;
    uint16_t action2;
    uint16_t step1;
} RastanPlayerGate8D0DInput;

typedef struct RastanPlayerGate8D0DResult
{
    RastanPlayerGateDisposition disposition;
    uint16_t probe1000Word;
    uint16_t raw44Delta;
    uint16_t action1;
    uint16_t action2;
    uint16_t step1;
    uint16_t posX;
    uint16_t delegateEntryOffset;
} RastanPlayerGate8D0DResult;

/* Exact routing of retail helper $02:8D0D for the standard player probe box. */
RastanPlayerGate8D0DResult Rastan_PlayerGate8D0D(
    const RastanPlayerGate8D0DInput *input,
    const RastanTerrainMemory *memory);

#endif
