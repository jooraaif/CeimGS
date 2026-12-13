/*
 CeimGS - Game pause

 Reconstruct original pause state and display operations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_pause.h"

#include <string.h>

static int pause_io_ready(const RastanPauseIo *io)
{
    if (io == 0 || io->screenBankE1 == 0 || io->artDecoded == 0 ||
        io->c035Word == 0 || io->c068Word == 0 || io->docRead == 0 ||
        io->docWrite == 0 || io->waitBody == 0)
        return 0;
    if (io->screenBankE1Size < (size_t)RASTAN_PAUSE_SCREEN_START +
                                  RASTAN_PAUSE_SCREEN_BYTES)
        return 0;
    if (io->artDecodedSize < (size_t)RASTAN_PAUSE_SCREEN_ROWS *
                                 RASTAN_PAUSE_ART_ROW_BYTES)
        return 0;
    return 1;
}

static void pause_restore_screen(
    const RastanPauseState *state,
    const RastanPauseIo *io)
{
    uint16_t saved = *io->c035Word;
    *io->c035Word = (uint16_t)(saved & 0xFFE7u);
    memcpy(io->screenBankE1 + RASTAN_PAUSE_SCREEN_START,
           state->savedScreen,
           RASTAN_PAUSE_SCREEN_BYTES);
    *io->c035Word = saved;
}

static void pause_draw_overlay(const RastanPauseIo *io)
{
    unsigned row;
    uint16_t saved = *io->c068Word;
    *io->c068Word = (uint16_t)(saved & 0xFFCFu);

    for (row = 0u; row < RASTAN_PAUSE_SCREEN_ROWS; ++row)
    {
        uint8_t *dst = io->screenBankE1 + RASTAN_PAUSE_SCREEN_START +
                       (size_t)row * RASTAN_PAUSE_SCREEN_STRIDE;
        const uint8_t *art = io->artDecoded +
                             (size_t)row * RASTAN_PAUSE_ART_ROW_BYTES;
        unsigned x;
        for (x = 0u; x < RASTAN_PAUSE_SCREEN_ROW_BYTES; ++x)
            dst[x] = (uint8_t)((dst[x] & art[RASTAN_PAUSE_ART_OR_BYTES + x]) |
                               art[x]);
    }

    *io->c068Word = saved;
}

bool Rastan_PauseOverlay(uint8_t *screen, size_t screenSize, const uint8_t *art, size_t artSize)
{
    RastanPauseIo io;
    uint16_t c068 = 0u;
    if (!screen || !art || screenSize < RASTAN_PAUSE_SCREEN_START + RASTAN_PAUSE_SCREEN_BYTES ||
       artSize < RASTAN_PAUSE_SCREEN_ROWS*RASTAN_PAUSE_ART_ROW_BYTES)return false;
    memset(&io, 0, sizeof(io));
    io.screenBankE1 = screen;
    io.artDecoded = art;
    io.c068Word = &c068;
    pause_draw_overlay(&io);
    return true;
}

static void pause_snapshot_and_halt_doc(
    RastanPauseState *state,
    const RastanPauseIo *io,
    RastanPauseResult *result)
{
    unsigned pass;
    unsigned reg;
    if (io->docAccess != 0)
        io->docAccess(io->docAccessControlWord, io->user);

    for (pass = 0u; pass < RASTAN_PAUSE_DOC_SNAPSHOT_PASSES; ++pass)
    {
        for (reg = RASTAN_PAUSE_DOC_FIRST_REG;
             reg <= RASTAN_PAUSE_DOC_LAST_REG;
             ++reg) {
            (void)io->docRead((uint8_t)reg, io->user);
            state->savedDocControl[reg - RASTAN_PAUSE_DOC_FIRST_REG] =
                io->docRead((uint8_t)reg, io->user);
            io->docWrite((uint8_t)reg, RASTAN_PAUSE_DOC_STOP_VALUE, io->user);
            result->docReadCount += 2u;
            result->docWriteCount += 1u;
        }
    }

    if (io->sharedSfxState != 0)
    {
        unsigned i;
        for (i = 0u; i < RASTAN_SFX_SLOT_COUNT; ++i)
            io->sharedSfxState->slotWord0[i] = 0xFFFFu;
    }
}

static void pause_restore_doc(
    const RastanPauseState *state,
    const RastanPauseIo *io,
    RastanPauseResult *result)
{
    unsigned reg;
    for (reg = RASTAN_PAUSE_DOC_FIRST_REG;
         reg <= RASTAN_PAUSE_DOC_LAST_REG;
         ++reg) {
        io->docWrite((uint8_t)reg,
                     state->savedDocControl[reg - RASTAN_PAUSE_DOC_FIRST_REG],
                     io->user);
        result->docWriteCount += 1u;
    }
}

RastanPauseStatus Rastan_PauseExecute(
    RastanPauseState *state,
    const RastanPauseIo *io,
    RastanPauseResult *resultOut)
{
    RastanPauseResult result;
    size_t halfCycles = 0u;

    if (state == 0)
        return RASTAN_PAUSE_BAD_ARGUMENT;
    if (!pause_io_ready(io))
        return RASTAN_PAUSE_MISSING_IO;

    memset(&result, 0, sizeof(result));
    result.rejoinPc = RASTAN_PAUSE_REJOIN_PC;

    memcpy(state->savedScreen,
           io->screenBankE1 + RASTAN_PAUSE_SCREEN_START,
           RASTAN_PAUSE_SCREEN_BYTES);
    pause_snapshot_and_halt_doc(state, io, &result);

    for (;;)
    {
        bool input;

        if (io->maxHalfCycles != 0u && halfCycles >= io->maxHalfCycles)
        {
            if (resultOut != 0)
                *resultOut = result;
            return RASTAN_PAUSE_HOST_LIMIT;
        }

        pause_draw_overlay(io);
        result.visibleDrawCount += 1u;
        input = io->waitBody(RASTAN_PAUSE_WAIT_TICKS, io->user);
        result.waitBodyCount += 1u;
        halfCycles += 1u;
        if (input)
        {
            result.resumedFromVisibleHalf = true;
            break;
        }

        pause_restore_screen(state, io);
        result.screenRestoreCount += 1u;

        if (io->maxHalfCycles != 0u && halfCycles >= io->maxHalfCycles)
        {
            if (resultOut != 0)
                *resultOut = result;
            return RASTAN_PAUSE_HOST_LIMIT;
        }

        input = io->waitBody(RASTAN_PAUSE_WAIT_TICKS, io->user);
        result.waitBodyCount += 1u;
        halfCycles += 1u;
        if (input)
        {
            result.resumedFromVisibleHalf = false;
            break;
        }
    }

    /* Retail always performs one final $2913 restore before $27E2. */
    pause_restore_screen(state, io);
    result.screenRestoreCount += 1u;
    pause_restore_doc(state, io, &result);

    if (resultOut != 0)
        *resultOut = result;
    return RASTAN_PAUSE_OK;
}

