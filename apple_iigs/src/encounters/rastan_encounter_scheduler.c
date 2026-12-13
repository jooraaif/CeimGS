/*
 CeimGS - Encounter dispatch

 Coordinate native encounter activation and scheduling.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_encounter_scheduler.h"

#include <stddef.h>

static uint16_t NextRng(const RastanEncounterSchedulerContext *context)
{
    return (context != NULL && context->rng != NULL) ? context->rng(context->user) : 0u;
}

static uint16_t ReadWord24(
    const RastanEncounterSchedulerContext *context,
    uint32_t address24)
{
    return (context != NULL && context->readWord24 != NULL)
        ? context->readWord24(address24, context->user)
        : 0u;
}

static uint16_t AbsSub16SignedBranch(uint16_t a, uint16_t b)
{
    uint16_t d = (uint16_t)(a - b);
    if ((d & 0x8000u) != 0u)
        d = (uint16_t)(~d + 1u);
    return d;
}

static bool AcceptClass(
    uint16_t rawFlag,
    uint16_t currentY,
    uint16_t baseY,
    uint16_t x,
    uint16_t *encounterClass,
    uint16_t *spawnX,
    uint16_t *spawnY)
{
    uint16_t cls = (uint16_t)(rawFlag & 0x003Fu);
    if (cls == 0u)
        return false;

    /* $3DAF..$3DBF: first nonzero class aborts the probe when >=128px away. */
    if (AbsSub16SignedBranch(currentY, baseY) >= 0x0080u)
    {
        if (encounterClass != NULL)
            * encounterClass = 0u;
        return true; /* terminal hit, but rejected */
    }

    if (encounterClass != NULL)
        * encounterClass = cls;
    if (spawnX != NULL)
        * spawnX = x;
    if (spawnY != NULL)
        * spawnY = (uint16_t)(currentY - 1u); /* shipping DEY before return */
    return true;
}

bool Rastan_EncounterProbe(
    const RastanEncounterFrame *frame,
    const RastanEncounterSchedulerContext *context,
    uint16_t *encounterClass,
    uint16_t *spawnX,
    uint16_t *spawnY)
{
    uint16_t x;
    uint16_t baseY;
    uint16_t currentY;
    uint16_t offset;
    uint16_t heightPixels;
    uint16_t passes = 2u;
    bool downFirst;

    if (encounterClass != NULL)
        * encounterClass = 0u;
    if (spawnX != NULL)
        * spawnX = 0u;
    if (spawnY != NULL)
        * spawnY = 0u;

    if (frame == NULL || context == NULL || context->rng == NULL ||
        context->readWord24 == NULL || encounterClass == NULL ||
        spawnX == NULL || spawnY == NULL)
        return false;

    /*
     * $3CF2..$3D13.  RNG&3 == 0 prefers X-128 when subtraction does not
     * borrow.  All other cases try X+128.  A right candidate outside the
     * current MAP width rerolls rather than falling back deterministically.
     */
    for (;;)
    {
        uint16_t r = (uint16_t)(NextRng(context) & 0x0003u);
        if (r == 0u && frame->playerX >= 0x0080u)
        {
            x = (uint16_t)(frame->playerX - 0x0080u);
            break;
        }

        x = (uint16_t)(frame->playerX + 0x0080u);
        if ((uint16_t)(x >> 3) < frame->mapWidthBytes)
            break;
    }

    x = (uint16_t)((x & 0x0FF0u) | 0x0008u);

    /* SEC / ADC #$001A is +$001B, followed by 32-pixel row alignment. */
    baseY = (uint16_t)((frame->playerY + 0x001Bu) & 0xFFE0u);
    currentY = baseY;
    heightPixels = (uint16_t)(frame->mapHeightRows << 5);

    {
        uint16_t rowIndexBytes = (uint16_t)(baseY << 1);
        uint16_t rowOffset = ReadWord24(
            context,
            RAST_ENCOUNTER_ROW_LOOKUP_BASE + (uint32_t)rowIndexBytes);
        uint16_t xByteOffset = (uint16_t)((x & 0x0FF0u) >> 3);
        offset = (uint16_t)(rowOffset + xByteOffset);
    }

    /* $3D48 LSR leaves RNG bit0 in carry; carry set selects downward first. */
    downFirst = (NextRng(context) & 1u) != 0u;

    if (downFirst)
    {
        for (;;)
        {
            uint16_t rawFlag = ReadWord24(
                context,
                RAST_ENCOUNTER_FLAG_BASE + offset);
            if ((rawFlag & 0x003Fu) != 0u)
            {
                bool terminal = AcceptClass(
                    rawFlag, currentY, baseY, x,
                    encounterClass, spawnX, spawnY);
                return terminal && encounterClass != NULL && *encounterClass != 0u;
            }

            offset = (uint16_t)(offset + frame->mapWidthBytes);
            currentY = (uint16_t)(currentY + 0x0020u);
            if (currentY < heightPixels)
                continue;

            --passes;
            if (passes == 0u)
                return false;

            /* Shipping enters the opposite scan from the lower boundary. */
            offset = (uint16_t)(offset - frame->mapWidthBytes);
            currentY = (uint16_t)(currentY - 0x0020u);
            break;
        }

        for (;;)
        {
            uint16_t rawFlag = ReadWord24(
                context,
                RAST_ENCOUNTER_FLAG_BASE + offset);
            if ((rawFlag & 0x003Fu) != 0u)
            {
                bool terminal = AcceptClass(
                    rawFlag, currentY, baseY, x,
                    encounterClass, spawnX, spawnY);
                return terminal && encounterClass != NULL && *encounterClass != 0u;
            }

            {
                bool noBorrow = currentY >= 0x0020u;
                offset = (uint16_t)(offset - frame->mapWidthBytes);
                currentY = (uint16_t)(currentY - 0x0020u);
                if (noBorrow)
                    continue;
            }

            --passes;
            return false;
        }
    }

    /* Upward-first path at $3D81. */
    for (;;)
    {
        uint16_t rawFlag = ReadWord24(
            context,
            RAST_ENCOUNTER_FLAG_BASE + offset);
        if ((rawFlag & 0x003Fu) != 0u)
        {
            bool terminal = AcceptClass(
                rawFlag, currentY, baseY, x,
                encounterClass, spawnX, spawnY);
            return terminal && encounterClass != NULL && *encounterClass != 0u;
        }

        {
            bool noBorrow = currentY >= 0x0020u;
            offset = (uint16_t)(offset - frame->mapWidthBytes);
            currentY = (uint16_t)(currentY - 0x0020u);
            if (noBorrow)
                continue;
        }

        --passes;
        if (passes == 0u)
            return false;

        /* $3D5B: recover row zero from the wrapped pre-row offset. */
        offset = (uint16_t)(offset + frame->mapWidthBytes);
        currentY = (uint16_t)(currentY + 0x0020u);
        break;
    }

    for (;;)
    {
        uint16_t rawFlag = ReadWord24(
            context,
            RAST_ENCOUNTER_FLAG_BASE + offset);
        if ((rawFlag & 0x003Fu) != 0u)
        {
            bool terminal = AcceptClass(
                rawFlag, currentY, baseY, x,
                encounterClass, spawnX, spawnY);
            return terminal && encounterClass != NULL && *encounterClass != 0u;
        }

        offset = (uint16_t)(offset + frame->mapWidthBytes);
        currentY = (uint16_t)(currentY + 0x0020u);
        if (currentY < heightPixels)
            continue;

        --passes;
        return false;
    }
}

RastanEncounterStepResult Rastan_EncounterSchedulerStep(
    RastanEncounterSchedulerState *state,
    const RastanEncounterFrame *frame,
    const RastanEncounterSchedulerContext *context,
    RastanEncounterSpawn *spawnOut)
{
    uint16_t cls;
    uint16_t x;
    uint16_t y;
    uint16_t slot;
    RastanEncounterSpawn spawn;

    if (state == NULL || frame == NULL || context == NULL)
        return RAST_ENCOUNTER_IDLE;

    state->encounterCooldown = (uint16_t)(state->encounterCooldown - 1u);
    if ((state->encounterCooldown & 0x8000u) == 0u)
        return RAST_ENCOUNTER_IDLE;

    /* $3DEC: every actual attempt clears the retry/cooldown word first. */
    state->encounterCooldown = 0u;

    if (frame->activeDcbCount >= 0x000Au)
        return RAST_ENCOUNTER_GATED_DCB_COUNT;
    if (state->dp68 >= 0x0004u)
        return RAST_ENCOUNTER_GATED_RAW68;

    if (!Rastan_EncounterProbe(frame, context, &cls, &x, &y))
        return RAST_ENCOUNTER_NO_NEAR_CLASS;

    /* $3E0B..$3E16: only a successful probe installs the next cooldown. */
    state->encounterCooldown = (uint16_t)((NextRng(context) & 0x003Fu) + 0x0008u);

    /* $3E17..$3E20: even byte offset 0..30 -> semantic slot 0..15. */
    slot = (uint16_t)((NextRng(context) & 0x001Eu) >> 1);

    spawn.encounterClass = cls;
    spawn.spawnX = x;
    spawn.spawnY = y;
    spawn.randomSlot = slot;
    spawn.choice = Rastan_EncounterChoiceForSlot(cls, slot);

    if (spawnOut != NULL)
        * spawnOut = spawn;
    if (context->dispatch != NULL)
        context->dispatch(&spawn, context->user);

    return RAST_ENCOUNTER_DISPATCHED;
}
