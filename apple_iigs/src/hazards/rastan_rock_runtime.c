/*
 CeimGS - Falling rock runtime

 Reconstruct native rock emission, movement and object state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_rock_runtime.h"

static const uint16_t kRockAnimOffsets[8] = {
    0,0,1,1,2,2,3,3
};

static const uint16_t kRockScriptAddresses[RAST_ROCK_SCRIPT_COUNT] = {
    0x6569,0x6591,0x65E1,0x6623,0x6659,0x6675,
    0x66CD,0x66E9,0x675B,0x67A5,0x67CD
};

/*
 * Exact decoded shipping script bytes represented as signed words.
 * Script grammar:
 *   first < 0 : END
 *   first == 0: EVENT (one word)
 *   first > 0 : duration, dx, dy (three words)
 */
static const int16_t kScript00[] = {
    63,0,7, 0, 2,0,-2, 1,0,-1, 2,0,2, 2,0,4, 3,0,6, -1
};
static const int16_t kScript02[] = {
    9,0,6, 1,0,3, 0, 7,-4,0, 5,-4,0, 3,-2,4, 3,0,4,
    0, 5,-4,0, 3,-2,4, 3,0,4, 0, 5,-4,0, 3,-2,4, 16,0,6, -1
};
static const int16_t kScript04[] = {
    9,0,6, 1,0,3, 0, 47,-4,0, 5,-4,0, 3,-2,4, 3,0,4,
    0, 5,-4,0, 3,-2,4, 3,0,4, 16,0,6, -1
};
static const int16_t kScript06[] = {
    9,0,6, 1,0,3, 0, 9,-4,0, 3,-2,4, 3,0,4,
    0, 5,-4,0, 3,-2,4, 16,0,6, -1
};
static const int16_t kScript08[] = {
    17,0,6, 0, 6,4,0, 28,4,8, 16,0,6, -1
};
static const int16_t kScript0A[] = {
    17,0,6, 0, 5,-4,0, 3,-2,4, 3,0,4,
    0, 5,-4,0, 3,-2,4, 3,0,4,
    0, 5,-4,0, 3,-2,4, 3,0,4,
    0, 5,-4,0, 3,-2,4, 16,0,6, -1
};
static const int16_t kScript0C[] = {
    17,0,6, 0, 6,4,0, 32,4,8, 16,0,6, -1
};
static const int16_t kScript0E[] = {
    17,0,6, 0, 5,-4,0, 3,-2,4, 3,0,4,
    0, 5,-4,0, 3,-2,4, 3,0,4,
    0, 9,-4,0, 3,-2,4, 3,0,4,
    0, 9,-4,0, 3,-2,4, 3,0,4,
    0, 9,-4,0, 3,-2,4, 3,0,4, 16,0,6, -1
};
static const int16_t kScript10[] = {
    17,0,6, 0, 3,-4,0, 3,-2,4, 3,0,4,
    0, 5,-4,0, 3,-2,4, 3,0,4,
    0, 5,-4,0, 3,-2,4, 3,0,4, 16,0,6, -1
};
static const int16_t kScript12[] = {
    26,0,6, 0, 2,0,-2, 1,0,-1, 2,0,2, 2,0,4, 16,0,6, -1
};
static const int16_t kScript14[] = {
    63,0,6, -1
};

static const int16_t *const kRockScripts[RAST_ROCK_SCRIPT_COUNT] = {
    kScript00,kScript02,kScript04,kScript06,kScript08,kScript0A,
    kScript0C,kScript0E,kScript10,kScript12,kScript14
};

const RastanRockCollisionBox g_rastanRockCollisionBox = {
    -5, 5, -12, 13, 0, RAST_ROCK_DAMAGE
};

uint16_t Rastan_RockScriptAddress(uint16_t action1)
{
    if ((action1 & 1u) != 0u || action1 > 0x14u)
        return 0;
    return kRockScriptAddresses[action1 >> 1];
}

bool Rastan_RockEmitterAdvance(RastanDcbView *parent)
{
    parent->xtra2 = (uint16_t)(parent->xtra2 - 1u);
    if (parent->xtra2 != 0u)
        return false;

    parent->xtra2 = parent->xtra1;
    return true;
}

void Rastan_RockEmitterInitChild(
    const RastanDcbView *parent, RastanDcbView *child)
{
    child->timer = 0x7FFFu;
    child->shapeSet = parent->shapeSet;
    child->action1 = parent->action1;
    child->xtra4 = parent->xtra4;
}

RastanDcbIndex Rastan_RockEmitterUpdate(RastanDcbIndex emitter)
{
    RastanDcbView parent = Rastan_DcbRead(emitter);
    RastanDcbIndex child;
    RastanDcbView c;

    if (!Rastan_RockEmitterAdvance(&parent))
    {
        Rastan_DcbWrite(emitter, &parent);
        return RASTAN_DCB_INVALID_INDEX;
    }

    Rastan_DcbWrite(emitter, &parent);

    child = Rastan_DcbAlloc(RAST_DCB_SCRIPTED_ROCK, parent.x, parent.y);
    if (child == RASTAN_DCB_INVALID_INDEX)
        return child;

    c = Rastan_DcbRead(child);
    Rastan_RockEmitterInitChild(&parent, &c);
    Rastan_DcbWrite(child, &c);
    return child;
}

void Rastan_ScriptedRockAdvanceAnimation(RastanDcbView *rock)
{
    /* $6490..$6499: STEP1 = (STEP1 + 2) & $000E. */
    rock->step1 = (uint16_t)((rock->step1 + 2u) & 0x000Eu);
}

RastanShapeId Rastan_ScriptedRockShape(const RastanDcbView *rock)
{
    uint16_t phase = (uint16_t)((rock->step1 >> 1) & 7u);
    return (RastanShapeId)(rock->xtra4 + kRockAnimOffsets[phase]);
}

RastanRockStepResult Rastan_ScriptedRockAdvanceMotion(
    RastanDcbView *rock, RastanRockEventHook eventHook, void *eventCtx)
{
    uint16_t scriptIndex;
    const int16_t *script;
    uint16_t cursor;

    /* $64C6: DEC XTRA1; BPL movement. */
    rock->xtra1 = (uint16_t)(rock->xtra1 - 1u);

    if ((int16_t)rock->xtra1 < 0)
    {
        if ((rock->action1 & 1u) != 0u || rock->action1 > 0x14u)
            return RAST_ROCK_STEP_FREED;

        scriptIndex = rock->action1 >> 1;
        script = kRockScripts[scriptIndex];

        /* STEP2 is a byte offset in shipping, so convert to word index. */
        cursor = (uint16_t)(rock->step2 >> 1);

        for (;;)
        {
            int16_t first = script[cursor];

            if (first < 0)
                return RAST_ROCK_STEP_FREED;

            if (first == 0)
            {
                rock->step2 = (uint16_t)(rock->step2 + 2u);
                if (eventHook != 0)
                    eventHook(eventCtx);
                cursor = (uint16_t)(rock->step2 >> 1);
                continue;
            }

            rock->xtra1 = (uint16_t)first;
            rock->xtra2 = (uint16_t)script[cursor + 1u];
            rock->xtra3 = (uint16_t)script[cursor + 2u];
            rock->step2 = (uint16_t)(rock->step2 + 6u);
            break;
        }
    }

    /* $6511..$6522: movement happens on the same update as a loaded record. */
    rock->x = (int16_t)(rock->x + (int16_t)rock->xtra2);
    rock->y = (int16_t)(rock->y + (int16_t)rock->xtra3);
    return RAST_ROCK_STEP_ALIVE;
}

RastanRockStepResult Rastan_ScriptedRockUpdate(
    RastanDcbView *rock, RastanRockEventHook eventHook, void *eventCtx)
{
    Rastan_ScriptedRockAdvanceAnimation(rock);
    return Rastan_ScriptedRockAdvanceMotion(rock, eventHook, eventCtx);
}
