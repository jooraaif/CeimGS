/*
 CeimGS - Original player action states

 Reconstruct the native player action state routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_retail_states.h"

static RastanTerrainProbeSetup PlayerSetup(uint16_t x, uint16_t y)
{
    RastanTerrainProbeSetup s;
    s.anchorX = (int16_t)x;
    s.anchorY = (int16_t)y;
    s.raw50 = -14;
    s.raw52 = 25;
    s.raw54 = -4;
    s.raw56 = 3;
    return s;
}

static int16_t FilterHorizontal(const RastanTerrainProbeSetup *setup,
                                int16_t requested,
                                const RastanTerrainMemory *memory)
{
    if (requested < 0)
        return (int16_t)Rastan_TerrainPrimitive3750WithX(
            setup, 0, requested, memory);
    return (int16_t)Rastan_TerrainPrimitive36F9WithX(
        setup, 0, requested, memory);
}

static uint16_t ClampSubtract4(uint16_t value)
{
    return (value < 4u) ? 0u : (uint16_t)(value - 4u);
}

static RastanPlayerRetailStateResult InitResult(
    const RastanPlayerRetailStateInput *in)
{
    RastanPlayerRetailStateResult r = {0};
    r.disposition = RASTAN_PLAYER_RETAIL_STAY;
    if (!in)
    {
        r.disposition = RASTAN_PLAYER_RETAIL_UNSUPPORTED_ACTION;
        return r;
    }
    r.action1 = in->action1;
    r.action2 = in->action2;
    r.step1 = in->step1;
    r.face = in->face;
    r.posX = in->posX;
    r.posY = in->posY;
    r.life = in->life;
    r.horizontalMomentum = in->horizontalMomentum;
    r.saved31C9 = in->saved31C9;
    r.effectiveInputWord = in->inputWord;
    return r;
}

static void JumpLaunchFromInput(RastanPlayerRetailStateResult *r,
                                uint16_t inputWord,
                                uint16_t raw9D2E,
                                const RastanTerrainMemory *memory)
{
    RastanPlayerAuxTerrainResult aux =
        Rastan_PlayerAux0400Probe9CD2(r->posX, r->posY, memory);
    RastanPlayerJumpLaunchResult launch =
        Rastan_PlayerJumpLaunch8F4F(inputWord, aux.resultWord != 0u, raw9D2E);
    r->aux0400Word = aux.resultWord;
    r->action1 = launch.action1;
    r->step1 = 0u;
    r->horizontalMomentum = launch.horizontalMomentum;
    r->effectiveInputWord = inputWord;
    r->requestService01B1_5024_C0C0_9000 = true;
    r->disposition = RASTAN_PLAYER_RETAIL_DELEGATE_JUMP_LAUNCH;
}

static RastanPlayerRetailStateResult State12(
    const RastanPlayerRetailStateInput *in,
    const RastanTerrainMemory *memory)
{
    RastanPlayerRetailStateResult r = InitResult(in);
    uint16_t combined;

    /* If LEFT is not held, retail forces right-facing. */
    if ((in->inputWord & RASTAN_INPUT_LEFT) == 0u)
        r.face = RASTAN_FACE_RIGHT;

    if ((in->buttonStatus & 0x4000u) != 0u)
    {
        uint16_t jumpInput = (uint16_t)(in->inputWord & 0x3FFFu);
        if ((in->inputWord & RASTAN_INPUT_LEFT) == 0u)
            jumpInput |= RASTAN_INPUT_RIGHT;
        JumpLaunchFromInput(&r, jumpInput, in->raw9D2E, memory);
        return r;
    }

    r.ground = Rastan_PlayerGroundProbe9C4B(
        r.posX, r.posY, in->rawA4, memory);
    combined = (uint16_t)(r.ground.firstRawWord | r.ground.secondRawWord);
    if ((combined & 0x0800u) == 0u)
    {
        r.action1 = RASTAN_PLAYER_STAND;
        r.step1 = 0u;
        r.disposition = RASTAN_PLAYER_RETAIL_DELEGATE_STAND;
        return r;
    }

    if ((in->inputWord & RASTAN_INPUT_LEFT) != 0u)
    {
        const uint16_t delta = (uint16_t)(in->raw44 - in->saved31C9);
        if ((delta & 1u) != 0u)
            return r;
    }

    /* Shipping adds +2 X then +4 Y, with ADC carry flowing into the Y add. */
    {
        const uint32_t sx = (uint32_t)r.posX + 2u;
        const uint16_t carry = (sx > 0xFFFFu) ? 1u : 0u;
        r.posX = (uint16_t)sx;
        r.posY = (uint16_t)(r.posY + 4u + carry);
    }
    return r;
}

static RastanPlayerRetailStateResult DrainState(
    const RastanPlayerRetailStateInput *in,
    uint16_t terminalStep)
{
    RastanPlayerRetailStateResult r = InitResult(in);
    r.life = ClampSubtract4(in->life);
    if (in->step1 == terminalStep)
    {
        r.step1 = (uint16_t)(in->step1 - 1u);
        r.raw48Increment = 1u;
    }
    return r;
}

static void PrepareAttachedJump(RastanPlayerRetailStateResult *r,
                                const RastanPlayerRetailStateInput *in,
                                const RastanTerrainMemory *memory)
{
    uint16_t jumpInput;
    r->posX &= 0xFFFEu;
    jumpInput = (uint16_t)(in->inputWord & 0x3FFFu);
    if ((in->face & 0x8000u) == 0u)
        jumpInput |= RASTAN_INPUT_LEFT;
    else
        jumpInput |= RASTAN_INPUT_RIGHT;
    r->saved31C9 = in->raw44;
    JumpLaunchFromInput(r, jumpInput, in->raw9D2E, memory);
}

static RastanPlayerRetailStateResult State1A(
    const RastanPlayerRetailStateInput *in,
    const RastanTerrainMemory *memory)
{
    RastanPlayerRetailStateResult r = InitResult(in);
    RastanPlayerAuxTerrainResult p;

    if (in->action2 == 0u)
        r.requestWrite8B52_8B54_8000 = true;

    if ((in->buttonStatus & 0x4000u) != 0u)
    {
        PrepareAttachedJump(&r, in, memory);
        return r;
    }

    p = Rastan_PlayerRect1000Probe9C00(r.posX, r.posY, memory);
    r.probe1000Word = p.resultWord;
    if (p.resultWord == 0u)
    {
        r.action1 = RASTAN_PLAYER_STAND;
        r.step1 = 0u;
        r.disposition = RASTAN_PLAYER_RETAIL_DELEGATE_STAND;
        return r;
    }

    /* Odd-word $9D2E maps input UP->V and DOWN->N. UP wins if both are set. */
    if ((in->raw9D2E & 0x4000u) != 0u)
    {
        const uint16_t oldY = r.posY;
        r.posY = (uint16_t)(r.posY - 3u);
        p = Rastan_PlayerRect1000Probe9C00(r.posX, r.posY, memory);
        r.probe1000Word = p.resultWord;
        if (p.resultWord == 0u)
            r.posY = oldY;
        r.step1 = (uint16_t)(in->step1 + 2u);
        if (r.step1 == 8u)
            r.step1 = 0u;
    }
    else if ((in->raw9D2E & 0x8000u) != 0u)
    {
        r.posY = (uint16_t)(r.posY + 3u);
        r.step1 = (uint16_t)(in->step1 - 2u);
        if ((int16_t)r.step1 < 0)
            r.step1 = 6u;
    }
    return r;
}

static RastanPlayerRetailStateResult State1C(
    const RastanPlayerRetailStateInput *in,
    const RastanTerrainMemory *memory)
{
    RastanPlayerRetailStateResult r = InitResult(in);
    r.step1 = 0u;
    if (in->action2 == 0u)
        r.requestWrite8B52_8B54_8000 = true;
    if ((in->buttonStatus & 0x4000u) != 0u)
        PrepareAttachedJump(&r, in, memory);
    return r;
}

static RastanPlayerRetailStateResult State20(
    const RastanPlayerRetailStateInput *in,
    const RastanTerrainMemory *memory)
{
    RastanPlayerRetailStateResult r = InitResult(in);
    if ((in->buttonStatus & 0x4000u) != 0u)
    {
        JumpLaunchFromInput(&r, in->inputWord, in->raw9D2E, memory);
        return r;
    }

    r.ground = Rastan_PlayerGroundProbe9C4B(
        r.posX, r.posY, in->rawA4, memory);
    if (r.ground.carry)
    {
        r.action1 = RASTAN_PLAYER_STAND;
        r.step1 = 0u;
        r.posY = (uint16_t)(((uint16_t)(r.posY + 33u) & 0xFFE0u)-26u);
        r.requestService01B1_4412_C0C0_0000 = true;
        r.disposition = RASTAN_PLAYER_RETAIL_DELEGATE_STAND;
        return r;
    }

    r.posY = (uint16_t)(r.posY + 4u);
    return r;
}

static RastanPlayerRetailStateResult State1E(
    const RastanPlayerRetailStateInput *in,
    const RastanTerrainMemory *memory)
{
    static const int16_t kY[3] = {-3, -6, -3};
    RastanPlayerRetailStateResult r = InitResult(in);
    const uint16_t oldStep = in->step1;

    r.step1 = (uint16_t)(oldStep + 1u);
    if (oldStep >= 3u)
    {
        RastanPlayerRetailStateInput next = *in;
        r.action1 = RASTAN_PLAYER_RAW_20;
        r.step1 = 0u;
        next.action1 = r.action1;
        next.step1 = 0u;
        r = State20(&next, memory);
        r.enteredState20ThisUpdate = true;
        if (r.disposition == RASTAN_PLAYER_RETAIL_STAY)
            r.disposition = RASTAN_PLAYER_RETAIL_ENTERED_20_SAME_UPDATE;
        return r;
    }

    r.posY = (uint16_t)(r.posY + (uint16_t)kY[oldStep]);
    {
        const RastanTerrainProbeSetup setup = PlayerSetup(in->posX, in->posY);
        const int16_t applied = FilterHorizontal(&setup, in->horizontalMomentum, memory);
        r.posX = (uint16_t)(r.posX + (uint16_t)applied);
        r.horizontalMomentum = in->horizontalMomentum;
    }
    return r;
}

RastanPlayerRetailStateResult Rastan_PlayerRetailStateStep(
    const RastanPlayerRetailStateInput *input,
    const RastanTerrainMemory *memory)
{
    if (!input)
        return InitResult(input);
    switch (input->action1)
    {
        case RASTAN_PLAYER_RAW_12:
            return State12(input, memory);
        case RASTAN_PLAYER_RAW_14:
            return DrainState(input, 0x0012u);
        case RASTAN_PLAYER_RAW_16:
            return DrainState(input, 0x0012u);
        case RASTAN_PLAYER_RAW_18:
            return DrainState(input, 0x0014u);
        case RASTAN_PLAYER_RAW_1A:
            return State1A(input, memory);
        case RASTAN_PLAYER_RAW_1C:
            return State1C(input, memory);
        case RASTAN_PLAYER_RAW_1E:
            return State1E(input, memory);
        case RASTAN_PLAYER_RAW_20:
            return State20(input, memory);
        default: {
            RastanPlayerRetailStateResult r = InitResult(input);
            r.disposition = RASTAN_PLAYER_RETAIL_UNSUPPORTED_ACTION;
            return r;
        }
    }
}
