/*
 CeimGS - Player movement

 Reconstruct player movement processing and terrain interaction.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_move.h"

#include <stddef.h>

#define PLAYER_MOVE_MAX_TRANSITIONS 64u
#define PLAYER_BUTTON_JUMP 0x4000u
#define PLAYER_BUTTON_ATTACK 0x8000u

static uint16_t Raw9D2EAlias(uint16_t faceChangeWord, uint16_t inputWord)
{
    return (uint16_t)(((faceChangeWord >> 8) & 0x00FFu) |
                      ((inputWord & 0x00FFu) << 8));
}

static void Service01B1(const RastanPlayerMoveServices *s,
                        uint16_t a, uint16_t x, uint16_t y)
{
    s->service01B1(a, x, y, s->user);
}

static void Service0087(const RastanPlayerMoveServices *s,
                        uint16_t a, uint16_t x, uint16_t y)
{
    s->service0087(a, x, y, s->user);
}

static void AdvanceRawA8(RastanPlayerMoveState *st)
{
    if (st->rawA8 >= 0)
    {
        st->rawA8 = (int16_t)((uint16_t)st->rawA8 - 1u);
        if (st->rawA8 == 0)
        {
            st->weaponSelector = 0u;
            st->rawA8 = (int16_t)((uint16_t)st->rawA8 - 1u);
        }
    }
}

static void ApplyPreludeAfterSample(RastanPlayerMoveState *st,
                                    const RastanPlayerMoveInputSample *sample)
{
    RastanPlayerPreludeState in;
    RastanPlayerPreludeResult r;

    in.paddleHorizontal = sample->paddleHorizontal;
    in.paddleVertical = sample->paddleVertical;
    in.buttonStatus = sample->buttonStatus;
    in.face = st->face;
    in.action1 = st->action1;
    in.posX = st->posX;
    in.posY = st->posY;
    in.rawA0 = st->rawA0;
    in.rawA2 = st->rawA2;
    in.rawA4 = st->rawA4;
    in.rawA6 = st->rawA6;

    /* $A8 was advanced before the sampled $9D2A input call. Pass -1 so the
     * component performs no second countdown while retaining the rest of the
     * exact Pass38 prelude. */
    in.rawA8 = -1;
    in.weaponSelector = st->weaponSelector;
    r = Rastan_PlayerPrelude(&in);

    st->paddleHorizontal = sample->paddleHorizontal;
    st->paddleVertical = sample->paddleVertical;
    st->buttonStatus = r.buttonStatus;
    st->inputWord = r.inputWord;
    st->faceChangeWord = r.faceChangeWord;
    st->raw9D2E = Raw9D2EAlias(st->faceChangeWord, st->inputWord);
    st->face = r.face;
    st->posX = r.posX;
    st->posY = r.posY;
    st->scrollType = 0u;
}

static RastanPlayerMoveResult Action2Tail(RastanPlayerMoveState *st,
                                                const RastanPlayerMoveServices *s)
{
    switch (st->action2)
    {
    case RAST_PLAYER_ACTION2_NONE: {
        RastanPlayerAttackStart a = Rastan_PlayerSelectAttack(
            st->buttonStatus, st->inputWord, st->action1);
        if (a.started != 0u)
        {
            if (a.requestRawService0301B1 != 0u)
                Service01B1(s, a.serviceA, a.serviceX, a.serviceY);
            st->action2 = a.state.action2;
            st->step2 = a.state.step2;
        }
        return RASTAN_PLAYER_MOVE_OK;
    }
    case RAST_PLAYER_ACTION2_ATTACK:
    case RAST_PLAYER_ACTION2_ATTACK_UP: {
        RastanPlayerAction2State a;
        a.action2 = st->action2;
        a.step2 = st->step2;
        a = Rastan_PlayerMaintainAttack(a, st->ringState45E7);
        st->action2 = a.action2;
        st->step2 = a.step2;
        return RASTAN_PLAYER_MOVE_OK;
    }
    case RAST_PLAYER_ACTION2_ATTACK_DOWN:
        return RASTAN_PLAYER_MOVE_OK;
    default:
        return RASTAN_PLAYER_MOVE_UNSUPPORTED_ACTION2;
    }
}

static void CommitGate8C4F(RastanPlayerMoveState *st,
                           const RastanPlayerGate8C4FResult *r,
                           const RastanPlayerMoveServices *s)
{
    if (r->requestRaw487D)
        s->fixedActivation(s->user);
    if (r->requestService0087_1000_FFFF_FF00)
        Service0087(s, 0x1000u, 0xFFFFu, 0xFF00u);

    if (r->disposition != RASTAN_PLAYER_GATE_CONTINUE)
    {
        st->action1 = r->action1;
        st->step1 = r->step1;
        st->posY = r->posY;
        st->saved31C9 = r->saved31C9;
    }
}

static RastanPlayerGate8C4FResult RunGate8C4F(
    RastanPlayerMoveState *st,
    const RastanPlayerMoveServices *s)
{
    RastanPlayerGate8C4FInput in;
    RastanPlayerGate8C4FResult r;
    in.posX = st->posX;
    in.posY = st->posY;
    in.rawA4 = st->rawA4;
    in.raw44 = st->raw44;
    r = Rastan_PlayerGate8C4F(&in, s->terrain);
    CommitGate8C4F(st, &r, s);
    return r;
}

static RastanPlayerGate8CD4Result RunGate8CD4(
    RastanPlayerMoveState *st,
    const RastanPlayerMoveServices *s)
{
    RastanPlayerGate8CD4Input in;
    RastanPlayerGate8CD4Result r;
    in.buttonStatus = st->buttonStatus;
    in.inputWord = st->inputWord;
    in.raw9D2E = st->raw9D2E;
    in.action2 = st->action2;
    in.step1 = st->step1;
    in.posX = st->posX;
    in.posY = st->posY;
    r = Rastan_PlayerGate8CD4(&in, s->terrain);
    if (r.requestService01B1_5024_C0C0_9000)
        Service01B1(s, 0x5024u, 0xC0C0u, 0x9000u);
    if (r.disposition != RASTAN_PLAYER_GATE_CONTINUE)
    {
        st->action1 = r.action1;
        st->action2 = r.action2;
        st->step1 = r.step1;
        st->horizontalMomentum = r.horizontalMomentum;
    }
    return r;
}

static RastanPlayerGate8D0DResult RunGate8D0D(
    RastanPlayerMoveState *st,
    const RastanPlayerMoveServices *s)
{
    RastanPlayerGate8D0DInput in;
    RastanPlayerGate8D0DResult r;
    in.posX = st->posX;
    in.posY = st->posY;
    in.raw44 = st->raw44;
    in.saved31C9 = st->saved31C9;
    in.action1 = st->action1;
    in.action2 = st->action2;
    in.step1 = st->step1;
    r = Rastan_PlayerGate8D0D(&in, s->terrain);
    if (r.disposition == RASTAN_PLAYER_GATE_DELEGATE_RAW_1A_MID)
    {
        st->action1 = r.action1;
        st->action2 = r.action2;
        st->step1 = r.step1;
        st->posX = r.posX;
    }
    return r;
}

static RastanPlayerMoveResult RunRaw1AMid9453(
    RastanPlayerMoveState *st,
    const RastanPlayerMoveServices *s)
{
    if ((st->raw9D2E & 0x4000u) != 0u)
    {
        RastanPlayerAuxTerrainResult p;
        const uint16_t oldY = st->posY;
        st->posY = (uint16_t)(st->posY - 3u);
        p = Rastan_PlayerRect1000Probe9C00(st->posX, st->posY, s->terrain);
        if (p.resultWord == 0u)
            st->posY = oldY;
        st->step1 = (uint16_t)(st->step1 + 2u);
        if (st->step1 == 8u)
            st->step1 = 0u;
    }
    else if ((st->raw9D2E & 0x8000u) != 0u)
    {
        st->posY = (uint16_t)(st->posY + 3u);
        st->step1 = (uint16_t)(st->step1 - 2u);
        if ((int16_t)st->step1 < 0)
            st->step1 = 6u;
    }
    return Action2Tail(st, s);
}

static void CommitRetailState(RastanPlayerMoveState *st,
                              const RastanPlayerRetailStateResult *r,
                              const RastanPlayerMoveServices *s)
{
    st->action1 = r->action1;
    st->action2 = r->action2;
    st->step1 = r->step1;
    st->face = r->face;
    st->posX = r->posX;
    st->posY = r->posY;
    st->life = r->life;
    st->horizontalMomentum = r->horizontalMomentum;
    st->saved31C9 = r->saved31C9;
    st->inputWord = r->effectiveInputWord;
    st->raw9D2E = Raw9D2EAlias(st->faceChangeWord, st->inputWord);
    st->raw48 = (uint16_t)(st->raw48 + r->raw48Increment);
    if (r->requestWrite8B52_8B54_8000)
    {
        st->raw8B52 = 0x8000u;
        st->raw8B54 = 0x8000u;
    }
    if (r->requestService01B1_5024_C0C0_9000)
        Service01B1(s, 0x5024u, 0xC0C0u, 0x9000u);
    if (r->requestService01B1_4412_C0C0_0000)
        Service01B1(s, 0x4412u, 0xC0C0u, 0x0000u);
}

static RastanPlayerRetailStateResult RunRetailState(
    RastanPlayerMoveState *st,
    const RastanPlayerMoveServices *s)
{
    RastanPlayerRetailStateInput in;
    RastanPlayerRetailStateResult r;
    in.action1 = st->action1;
    in.action2 = st->action2;
    in.step1 = st->step1;
    in.face = st->face;
    in.posX = st->posX;
    in.posY = st->posY;
    in.life = st->life;
    in.horizontalMomentum = st->horizontalMomentum;
    in.saved31C9 = st->saved31C9;
    in.inputWord = st->inputWord;
    in.buttonStatus = st->buttonStatus;
    in.raw9D2E = st->raw9D2E;
    in.rawA4 = st->rawA4;
    in.raw44 = st->raw44;
    r = Rastan_PlayerRetailStateStep(&in, s->terrain);
    CommitRetailState(st, &r, s);
    return r;
}

static void LandFromFall(RastanPlayerMoveState *st,
                         const RastanPlayerMoveServices *s)
{
    st->action1 = RASTAN_PLAYER_STAND;
    st->step1 = 0u;
    if (st->rawA4 < 0)
        st->posY = (uint16_t)(st->rawA6 - 25u);
    else
        st->posY = (uint16_t)(((uint16_t)(st->posY + 33u) & 0xFFE0u) - 26u);
    Service01B1(s, 0x4412u, 0xC0C0u, 0x0000u);
}

static void LandFromDownJump(RastanPlayerMoveState *st,
                             const RastanPlayerMoveServices *s)
{
    st->action1 = RASTAN_PLAYER_STAND;
    st->step1 = 0u;
    if (st->rawA4 < 0)
        st->posY = (uint16_t)(st->rawA6 - 25u);
    else
        st->posY = (uint16_t)(((uint16_t)(st->posY + 25u) & 0xFFE0u) - 26u);
    Service01B1(s, 0x4412u, 0xC0C0u, 0x0000u);
}

static void EnterHazardFromGround(RastanPlayerMoveState *st,
                                  const RastanPlayerGroundProbeResult *g,
                                  const RastanPlayerMoveServices *s)
{
    Service0087(s, 0x1000u, 0xFFFFu, 0xFF00u);
    st->step1 = 0u;
    st->action1 = (g->resultWord & 0x0200u) != 0u
        ? RASTAN_PLAYER_RAW_16
        : RASTAN_PLAYER_RAW_14;
}

static void EnterSlide(RastanPlayerMoveState *st,
                       uint16_t slideWord,
                       const RastanPlayerMoveServices *s)
{
    if ((slideWord & 0x0040u) != 0u && (st->posX & 0x000Fu) >= 4u)
        st->posY = (uint16_t)(st->posY - 32u);
    Service01B1(s, 0x4412u, 0xC0C0u, 0x0000u);
    st->posY = (uint16_t)((((uint16_t)(st->posY + 26u) & 0xFFE0u) - 26u) +
                          ((st->posX & 0x000Fu) << 1));
    st->action1 = RASTAN_PLAYER_RAW_12;
    st->saved31C9 = st->raw44;
}

static RastanPlayerMoveResult RunController(
    RastanPlayerMoveState *st,
    const RastanPlayerMoveServices *s)
{
    unsigned transitions = 0u;

    for (;;)
    {
        RastanPlayerMoveResult ar;
        if (++transitions > PLAYER_MOVE_MAX_TRANSITIONS)
            return RASTAN_PLAYER_MOVE_TRANSITION_LIMIT;

        switch (st->action1)
        {
        case RASTAN_PLAYER_STAND: {
            RastanPlayerGate8C4FResult g = RunGate8C4F(st, s);
            if (g.disposition != RASTAN_PLAYER_GATE_CONTINUE)
                continue;
            {
                RastanPlayerGate8CD4Result j = RunGate8CD4(st, s);
                if (j.disposition != RASTAN_PLAYER_GATE_CONTINUE)
                    continue;
            }
            if ((st->inputWord & (RASTAN_INPUT_LEFT | RASTAN_INPUT_RIGHT)) != 0u)
            {
                st->action1 = RASTAN_PLAYER_START_WALK;
                st->step1 = 0u;
                continue;
            }
            return Action2Tail(st, s);
        }

        case RASTAN_PLAYER_START_WALK:
        case RASTAN_PLAYER_WALK: {
            RastanPlayerGate8C4FResult g = RunGate8C4F(st, s);
            RastanPlayerGate8D0DResult t;
            RastanPlayerWalkKernelInput wi;
            RastanPlayerWalkKernelResult wr;
            if (g.disposition != RASTAN_PLAYER_GATE_CONTINUE)
                continue;
            t = RunGate8D0D(st, s);
            if (t.disposition == RASTAN_PLAYER_GATE_DELEGATE_RAW_1A_MID)
                return RunRaw1AMid9453(st, s);
            {
                RastanPlayerGate8CD4Result j = RunGate8CD4(st, s);
                if (j.disposition != RASTAN_PLAYER_GATE_CONTINUE)
                    continue;
            }
            if ((st->inputWord & (RASTAN_INPUT_LEFT | RASTAN_INPUT_RIGHT)) == 0u)
            {
                st->action1 = RASTAN_PLAYER_STAND;
                st->step1 = 0u;
                continue;
            }
            wi.action1 = st->action1;
            wi.step1 = st->step1;
            wi.inputWord = st->inputWord;
            wi.faceChangeWord = st->faceChangeWord;
            wi.raw30D9 = st->raw30D9;
            wi.posX = st->posX;
            wi.posY = st->posY;
            wr = Rastan_PlayerWalkKernel(&wi, s->terrain);
            st->faceChangeWord = 0u; /* shipping consumes $9D2D here */
            st->raw9D2E = Raw9D2EAlias(st->faceChangeWord, st->inputWord);
            st->action1 = wr.action1;
            st->step1 = wr.step1;
            st->posX = wr.posX;
            if (wr.stoppedToStand)
            {
                st->action1 = RASTAN_PLAYER_STAND;
                st->step1 = 0u;
                continue;
            }
            return Action2Tail(st, s);
        }

        case RASTAN_PLAYER_CROUCH:
            if ((st->buttonStatus & PLAYER_BUTTON_JUMP) != 0u)
            {
                RastanPlayerAuxTerrainResult aux;
                RastanPlayerJumpLaunchResult launch;
                Service01B1(s, 0x5024u, 0xC0C0u, 0x9000u);
                aux = Rastan_PlayerAux0400Probe9CD2(st->posX, st->posY, s->terrain);
                launch = Rastan_PlayerJumpLaunch8F4F(
                    st->inputWord, aux.resultWord != 0u, st->raw9D2E);
                st->action1 = launch.action1;
                st->step1 = 0u;
                st->horizontalMomentum = launch.horizontalMomentum;
                continue;
            }
            if ((st->inputWord & RASTAN_INPUT_DOWN) != 0u)
                return Action2Tail(st, s);
            st->action1 = RASTAN_PLAYER_STAND;
            st->step1 = 0u;
            continue;

        case RASTAN_PLAYER_FALL: {
            RastanPlayerAuxTerrainResult aux =
                Rastan_PlayerAux0400Probe9CD2(st->posX, st->posY, s->terrain);
            RastanPlayerGroundProbeResult ground;
            uint16_t combined;
            if (aux.resultWord != 0u && (st->buttonStatus & PLAYER_BUTTON_JUMP) != 0u)
            {
                RastanPlayerJumpLaunchResult launch;
                Service01B1(s, 0x5024u, 0xC0C0u, 0x9000u);
                launch = Rastan_PlayerJumpLaunch8F4F(
                    st->inputWord, true, st->raw9D2E);
                st->action1 = launch.action1;
                st->step1 = 0u;
                st->horizontalMomentum = launch.horizontalMomentum;
                continue;
            }
            ground = Rastan_PlayerGroundProbe9C4B(
                st->posX, st->posY, st->rawA4, s->terrain);
            if ((ground.resultWord & 0x0800u) != 0u)
            {
                EnterSlide(st, ground.resultWord, s);
                continue;
            }
            if (ground.carry)
            {
                LandFromFall(st, s);
                continue; /* retail FALL tail-jumps STAND on the landing frame */
            }
            if ((ground.resultWord & 0x0300u) != 0u)
            {
                EnterHazardFromGround(st, &ground, s);
                continue;
            }
            combined = (uint16_t)(ground.firstRawWord | ground.secondRawWord);
            if ((combined & 0x0800u) != 0u)
            {
                EnterSlide(st, combined, s);
                continue;
            }
            {
                RastanPlayerGate8D0DResult t = RunGate8D0D(st, s);
                if (t.disposition == RASTAN_PLAYER_GATE_DELEGATE_RAW_1A_MID)
                    return RunRaw1AMid9453(st, s);
            }
            st->posY = (uint16_t)(st->posY + 8u);
            return Action2Tail(st, s);
        }

        case RASTAN_PLAYER_JUMP_UP:
        case RASTAN_PLAYER_HIGH_JUMP_UP: {
            RastanPlayerGate8D0DResult t = RunGate8D0D(st, s);
            RastanPlayerJumpKernelInput ji;
            RastanPlayerJumpKernelResult jr;
            const uint16_t limit = st->action1 == RASTAN_PLAYER_JUMP_UP ? 6u : 8u;
            if (t.disposition == RASTAN_PLAYER_GATE_DELEGATE_RAW_1A_MID)
                return RunRaw1AMid9453(st, s);
            if (st->step1 >= limit)
            {
                st->action1 = st->action1 == RASTAN_PLAYER_JUMP_UP
                    ? RASTAN_PLAYER_JUMP_DOWN
                    : RASTAN_PLAYER_HIGH_JUMP_DN;
                st->step1 = 0u;
                continue; /* exact tail jump re-enters the DOWN handler/gate */
            }
            ji.action1 = st->action1;
            ji.step1 = st->step1;
            ji.posX = st->posX;
            ji.posY = st->posY;
            ji.horizontalMomentum = st->horizontalMomentum;
            jr = Rastan_PlayerJumpKernel(&ji, s->terrain);
            st->action1 = jr.action1;
            st->step1 = jr.step1;
            st->posX = jr.posX;
            st->posY = jr.posY;
            st->horizontalMomentum = jr.horizontalMomentum;
            return Action2Tail(st, s);
        }

        case RASTAN_PLAYER_JUMP_DOWN:
        case RASTAN_PLAYER_HIGH_JUMP_DN: {
            const bool low = st->action1 == RASTAN_PLAYER_JUMP_DOWN;
            const uint16_t limit = low ? 6u : 8u;
            RastanPlayerGate8D0DResult t = RunGate8D0D(st, s);
            RastanPlayerJumpKernelInput ji;
            RastanPlayerJumpKernelResult jr;
            RastanPlayerGroundProbeResult ground;
            if (t.disposition == RASTAN_PLAYER_GATE_DELEGATE_RAW_1A_MID)
                return RunRaw1AMid9453(st, s);
            if (st->step1 >= limit)
            {
                st->action1 = RASTAN_PLAYER_FALL;
                st->step1 = 0u;
                continue;
            }
            ji.action1 = st->action1;
            ji.step1 = st->step1;
            ji.posX = st->posX;
            ji.posY = st->posY;
            ji.horizontalMomentum = st->horizontalMomentum;
            jr = Rastan_PlayerJumpKernel(&ji, s->terrain);
            st->action1 = jr.action1;
            st->step1 = jr.step1;
            st->posX = jr.posX;
            st->posY = jr.posY;
            st->horizontalMomentum = jr.horizontalMomentum;
            ar = Action2Tail(st, s); /* shipping does this before the landing probe */
            if (ar != RASTAN_PLAYER_MOVE_OK)
                return ar;
            /* $901B/$91B4 call $9AB4 once at entry. $9C4B reads saved
             * DP $4A/$4C, not the subsequently updated visible position. */
            ground = Rastan_PlayerGroundProbe9C4B(
                ji.posX, ji.posY, st->rawA4, s->terrain);
            if ((ground.resultWord & 0x0800u) != 0u)
            {
                EnterSlide(st, ground.resultWord, s);
                continue;
            }
            if (ground.carry)
            {
                if (low && (ground.resultWord & 0x0040u) != 0u)
                    return RASTAN_PLAYER_MOVE_OK; /* $90CB BIT #$0040 / BNE RTS */
                LandFromDownJump(st, s);
                return RASTAN_PLAYER_MOVE_OK;
            }
            if ((ground.resultWord & 0x0300u) != 0u)
            {
                EnterHazardFromGround(st, &ground, s);
                continue;
            }
            return RASTAN_PLAYER_MOVE_OK;
        }

        case RASTAN_PLAYER_RAW_12:
        case RASTAN_PLAYER_RAW_14:
        case RASTAN_PLAYER_RAW_16:
        case RASTAN_PLAYER_RAW_18:
        case RASTAN_PLAYER_RAW_1A:
        case RASTAN_PLAYER_RAW_1C:
        case RASTAN_PLAYER_RAW_1E:
        case RASTAN_PLAYER_RAW_20: {
            RastanPlayerRetailStateResult r = RunRetailState(st, s);
            switch (r.disposition)
            {
            case RASTAN_PLAYER_RETAIL_DELEGATE_STAND:
            case RASTAN_PLAYER_RETAIL_DELEGATE_JUMP_LAUNCH:
                continue;
            case RASTAN_PLAYER_RETAIL_ENTERED_20_SAME_UPDATE:
            case RASTAN_PLAYER_RETAIL_STAY:
                if (st->action1 == RASTAN_PLAYER_RAW_14 ||
                    st->action1 == RASTAN_PLAYER_RAW_16 ||
                    st->action1 == RASTAN_PLAYER_RAW_18)
                    return RASTAN_PLAYER_MOVE_OK; /* these handlers RTS directly */
                return Action2Tail(st, s);
            case RASTAN_PLAYER_RETAIL_UNSUPPORTED_ACTION:
            default:
                return RASTAN_PLAYER_MOVE_UNSUPPORTED_ACTION;
            }
        }

        default:
            return RASTAN_PLAYER_MOVE_UNSUPPORTED_ACTION;
        }
    }
}

RastanPlayerMoveResult Rastan_PlayerMoveStep(
    RastanPlayerMoveState *state,
    const RastanPlayerMoveServices *services,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT])
{
    RastanPlayerMoveInputSample sample;
    RastanPlayerMoveResult r;

    if (state == NULL || services == NULL || offsetTable == NULL || sizeTable == NULL)
        return RASTAN_PLAYER_MOVE_INVALID_ARGUMENT;

    if (services->terrain == NULL || services->terrain->readWord24 == NULL ||
        services->sampleInput == NULL || services->service0087 == NULL ||
        services->service01B1 == NULL || services->fixedActivation == NULL ||
        services->cameraTail == NULL)
        return RASTAN_PLAYER_MOVE_MISSING_SERVICE;

    /* $8B9E countdown occurs before $9D2A/input sampling. */
    AdvanceRawA8(state);
    sample.paddleHorizontal = 0u;
    sample.paddleVertical = 0u;
    sample.buttonStatus = 0u;
    services->sampleInput(&sample, services->user);
    ApplyPreludeAfterSample(state, &sample);

    if (Rastan_PlayerActionHandlerOffset(state->action1) == 0u)
        return RASTAN_PLAYER_MOVE_UNSUPPORTED_ACTION;

    r = RunController(state, services);
    if (r != RASTAN_PLAYER_MOVE_OK)
        return r;

    /* $8C22..$8C27 clear the shared contact mailbox only after the Action1 JSR. */
    state->rawA4 = 0;
    state->rawA0 = 0;
    state->rawA2 = 0;

    /* $8C2A JMP $94F9 -> JSL $03:C867; RTS. */
    if (!services->cameraTail(state, offsetTable, sizeTable, services->user))
        return RASTAN_PLAYER_MOVE_CAMERA_FAILED;

    return RASTAN_PLAYER_MOVE_OK;
}

