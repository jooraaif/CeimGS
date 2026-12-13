/*
 CeimGS - Player input scratch state interface

 Types and declarations for player input scratch state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_INPUT_SCRATCH_H
#define RASTAN_PLAYER_INPUT_SCRATCH_H

#include <stdbool.h>
#include <stdint.h>

enum
{
    RAST_PLAYER_INPUT_FACE_CHANGE_ADDR = 0x9D2D,
    RAST_PLAYER_INPUT_ODD_ALIAS_ADDR   = 0x9D2E,
    RAST_PLAYER_INPUT_DIRECTION_ADDR   = 0x9D2F,

    RAST_PLAYER_INPUT_LEFT  = 0x4000,
    RAST_PLAYER_INPUT_RIGHT = 0x8000,
    RAST_PLAYER_INPUT_UP    = 0x0040,
    RAST_PLAYER_INPUT_DOWN  = 0x0080,

    RAST_PLAYER_FACE_LEFT         = 0x0000,
    RAST_PLAYER_FACE_RIGHT        = 0x8000,
    RAST_PLAYER_FACE_CHANGED_MARK = 0xFFFF
};

typedef struct RastanPlayerInputScratch
{
    uint16_t facing;
    uint16_t faceChangeMarker;
    uint16_t directionWord;
} RastanPlayerInputScratch;

extern const uint16_t g_rastanFaceChangeWriterPcs[3];
extern const uint16_t g_rastanFaceChangeConsumerPcs[2];
extern const uint16_t g_rastanInputOddAliasConsumerPcs[3];
extern const uint16_t g_rastanDirectionWriterPcs[4];

/* Exact released 32/64 paddle threshold conversion at $02:8BB4..$8BFE. */
RastanPlayerInputScratch Rastan_PlayerInputScratchBuild(
    uint16_t horizontalPaddle,
    uint16_t verticalPaddle,
    uint16_t previousFacing);

/*
 * Little-endian word physically read at odd address $9D2E:
 *   low byte  = high byte of $9D2D
 *   high byte = low byte of $9D2F
 */
uint16_t Rastan_PlayerInputOddAliasWord(
    uint16_t faceChangeMarker,
    uint16_t directionWord);

bool Rastan_PlayerInputOddAliasHasUp(uint16_t oddAliasWord);
bool Rastan_PlayerInputOddAliasHasDown(uint16_t oddAliasWord);

/* START_WALK/WALK semantics: BIT marker; STZ marker; BMI means changed. */
bool Rastan_PlayerFaceChangeConsume(uint16_t *faceChangeMarker);

bool Rastan_PlayerFaceChangeIsWriterPc(uint16_t pc);
bool Rastan_PlayerFaceChangeIsConsumerPc(uint16_t pc);
bool Rastan_PlayerInputOddAliasIsConsumerPc(uint16_t pc);
bool Rastan_PlayerDirectionIsWriterPc(uint16_t pc);

#endif
