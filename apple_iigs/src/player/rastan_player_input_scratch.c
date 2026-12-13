/*
 CeimGS - Player input scratch state

 Prepare native sampled input and temporary player control state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_input_scratch.h"

#include <stddef.h>

const uint16_t g_rastanFaceChangeWriterPcs[3] = {
    0x8BB4u, 0x8BD3u, 0x8BE3u
};

const uint16_t g_rastanFaceChangeConsumerPcs[2] = {
    0x8D71u, 0x8DDDu
};

const uint16_t g_rastanInputOddAliasConsumerPcs[3] = {
    0x8F82u, 0x9453u, 0x954Fu
};

const uint16_t g_rastanDirectionWriterPcs[4] = {
    0x8BFCu, 0x9340u, 0x942Eu, 0x94E2u
};

static bool contains_pc(const uint16_t *pcs, size_t count, uint16_t pc)
{
    size_t i;
    for (i = 0; i < count; ++i)
        if (pcs[i] == pc)
            return true;
    return false;
}

RastanPlayerInputScratch Rastan_PlayerInputScratchBuild(
    uint16_t horizontalPaddle,
    uint16_t verticalPaddle,
    uint16_t previousFacing)
{
    RastanPlayerInputScratch out;
    uint16_t direction = 0u;
    uint16_t facing = previousFacing;
    uint16_t changed = 0u;

    if (horizontalPaddle < 0x0020u)
    {
        direction = RAST_PLAYER_INPUT_LEFT;
        if ((previousFacing & 0x8000u) != 0u)
            changed = RAST_PLAYER_FACE_CHANGED_MARK;
        facing = RAST_PLAYER_FACE_LEFT;
    }
    else if (horizontalPaddle >= 0x0040u)
    {
        direction = RAST_PLAYER_INPUT_RIGHT;
        if ((previousFacing & 0x8000u) == 0u)
            changed = RAST_PLAYER_FACE_CHANGED_MARK;
        facing = RAST_PLAYER_FACE_RIGHT;
    }

    if (verticalPaddle < 0x0020u)
        direction = (uint16_t)(direction | RAST_PLAYER_INPUT_UP);
    else if (verticalPaddle >= 0x0040u)
        direction = (uint16_t)(direction | RAST_PLAYER_INPUT_DOWN);

    out.facing = facing;
    out.faceChangeMarker = changed;
    out.directionWord = direction;
    return out;
}

uint16_t Rastan_PlayerInputOddAliasWord(
    uint16_t faceChangeMarker,
    uint16_t directionWord)
{
    return (uint16_t)(((directionWord & 0x00FFu) << 8) |
                      ((faceChangeMarker >> 8) & 0x00FFu));
}

bool Rastan_PlayerInputOddAliasHasUp(uint16_t oddAliasWord)
{
    return (oddAliasWord & 0x4000u) != 0u;
}

bool Rastan_PlayerInputOddAliasHasDown(uint16_t oddAliasWord)
{
    return (oddAliasWord & 0x8000u) != 0u;
}

bool Rastan_PlayerFaceChangeConsume(uint16_t *faceChangeMarker)
{
    bool changed;
    if (faceChangeMarker == NULL)
        return false;
    changed = ((int16_t)*faceChangeMarker < 0);
    *faceChangeMarker = 0u;
    return changed;
}

bool Rastan_PlayerFaceChangeIsWriterPc(uint16_t pc)
{
    return contains_pc(g_rastanFaceChangeWriterPcs, 3u, pc);
}

bool Rastan_PlayerFaceChangeIsConsumerPc(uint16_t pc)
{
    return contains_pc(g_rastanFaceChangeConsumerPcs, 2u, pc);
}

bool Rastan_PlayerInputOddAliasIsConsumerPc(uint16_t pc)
{
    return contains_pc(g_rastanInputOddAliasConsumerPcs, 3u, pc);
}

bool Rastan_PlayerDirectionIsWriterPc(uint16_t pc)
{
    return contains_pc(g_rastanDirectionWriterPcs, 4u, pc);
}
