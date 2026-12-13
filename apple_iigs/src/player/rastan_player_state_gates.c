/*
 CeimGS - Player state gates

 Reconstruct native state-dependent admission and transition checks.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_state_gates.h"

#include <stddef.h>

static RastanPlayerGate8C4FResult Init8C4F(void)
{
    RastanPlayerGate8C4FResult r = {0};
    r.disposition = RASTAN_PLAYER_GATE_CONTINUE;
    return r;
}

RastanPlayerGate8C4FResult Rastan_PlayerGate8C4F(
    const RastanPlayerGate8C4FInput *input,
    const RastanTerrainMemory *memory)
{
    RastanPlayerGate8C4FResult r = Init8C4F();
    uint16_t combined;

    if (input == NULL)
        return r;

    r.action1 = RASTAN_PLAYER_STAND;
    r.step1 = 0u;
    r.posY = input->posY;
    r.saved31C9 = input->raw44;
    r.ground = Rastan_PlayerGroundProbe9C4B(
        input->posX, input->posY, input->rawA4, memory);

    if (r.ground.carry)
    {
        if ((r.ground.resultWord & 0x0080u) != 0u)
            r.requestRaw487D = true;
        return r;
    }

    if ((r.ground.resultWord & 0x0300u) != 0u)
    {
        r.requestService0087_1000_FFFF_FF00 = true;
        r.step1 = 0u;
        if ((r.ground.resultWord & 0x0200u) != 0u)
        {
            r.action1 = RASTAN_PLAYER_RAW_16;
            r.disposition = RASTAN_PLAYER_GATE_DELEGATE_RAW_16;
        }
        else
        {
            r.action1 = RASTAN_PLAYER_RAW_14;
            r.disposition = RASTAN_PLAYER_GATE_DELEGATE_RAW_14;
        }
        return r;
    }

    combined = (uint16_t)(r.ground.firstRawWord | r.ground.secondRawWord);
    if ((combined & 0x0800u) != 0u)
    {
        const uint16_t aligned = (uint16_t)(((uint16_t)(input->posY + 26u) & 0xFFE0u) - 26u);
        r.posY = (uint16_t)(aligned + ((input->posX & 0x000Fu) << 1));
        r.action1 = RASTAN_PLAYER_RAW_12;
        r.step1 = 0u;
        r.saved31C9 = input->raw44;
        r.disposition = RASTAN_PLAYER_GATE_DELEGATE_RAW_12;
        return r;
    }

    r.action1 = RASTAN_PLAYER_FALL;
    r.step1 = 0u;
    r.disposition = RASTAN_PLAYER_GATE_DELEGATE_FALL;
    return r;
}

RastanPlayerGate8CD4Result Rastan_PlayerGate8CD4(
    const RastanPlayerGate8CD4Input *input,
    const RastanTerrainMemory *memory)
{
    RastanPlayerGate8CD4Result r = {0};

    r.disposition = RASTAN_PLAYER_GATE_CONTINUE;
    if (input == NULL)
        return r;

    r.action1 = RASTAN_PLAYER_STAND;
    r.action2 = input->action2;
    r.step1 = input->step1;

    if ((input->buttonStatus & 0x4000u) != 0u)
    {
        const RastanPlayerAuxTerrainResult aux =
            Rastan_PlayerAux0400Probe9CD2(input->posX, input->posY, memory);
        const RastanPlayerJumpLaunchResult launch =
            Rastan_PlayerJumpLaunch8F4F(
                input->inputWord, aux.resultWord != 0u, input->raw9D2E);
        r.disposition = RASTAN_PLAYER_GATE_DELEGATE_JUMP_LAUNCH;
        r.action1 = launch.action1;
        r.step1 = 0u;
        r.horizontalMomentum = launch.horizontalMomentum;
        r.aux0400Word = aux.resultWord;
        r.requestService01B1_5024_C0C0_9000 = true;
        return r;
    }

    if ((input->inputWord & RASTAN_INPUT_DOWN) != 0u)
    {
        if (r.action2 == 4u)
            r.action2 = 2u;
        r.action1 = RASTAN_PLAYER_CROUCH;
        r.disposition = RASTAN_PLAYER_GATE_DELEGATE_CROUCH;
    }
    return r;
}

RastanPlayerGate8D0DResult Rastan_PlayerGate8D0D(
    const RastanPlayerGate8D0DInput *input,
    const RastanTerrainMemory *memory)
{
    RastanPlayerGate8D0DResult r = {0};
    RastanPlayerAuxTerrainResult probe;

    r.disposition = RASTAN_PLAYER_GATE_CONTINUE;
    if (input == NULL)
        return r;

    r.action1 = input->action1;
    r.action2 = input->action2;
    r.step1 = input->step1;
    r.posX = input->posX;

    probe = Rastan_PlayerRect1000Probe9C00(input->posX, input->posY, memory);
    r.probe1000Word = probe.resultWord;
    if (probe.resultWord == 0u)
        return r;

    r.raw44Delta = (uint16_t)(input->raw44 - input->saved31C9);
    if (r.raw44Delta < 6u)
        return r;

    r.action1 = RASTAN_PLAYER_RAW_1A;
    r.action2 = 0u;
    r.step1 = 0u;
    r.posX = (uint16_t)((input->posX & 0xFFF0u) | 0x0008u);
    r.delegateEntryOffset = 0x9453u;
    r.disposition = RASTAN_PLAYER_GATE_DELEGATE_RAW_1A_MID;
    return r;
}
