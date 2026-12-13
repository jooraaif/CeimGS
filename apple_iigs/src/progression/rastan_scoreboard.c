/*
 CeimGS - Scoreboard presentation

 Reconstruct the native score display and update routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_scoreboard.h"

#include "rastan_numeric_text.h"
#include "rastan_text_renderer.h"

#include <stddef.h>

static RastanScoreboardDrawField make_field(
    uint16_t x, uint16_t style, uint16_t valueWord)
{
    RastanScoreboardDrawField f;
    f.x = x;
    f.y = RAST_SCOREBOARD_ROW_Y;
    f.style = style;
    f.valueWord = valueWord;
    f.digitWidthArg = RAST_SCOREBOARD_DIGIT_WIDTH_ARG;
    return f;
}

static bool score32_greater(
    uint16_t lhsLo, uint16_t lhsHi,
    uint16_t rhsLo, uint16_t rhsHi)
{
    if (lhsHi != rhsHi)
        return lhsHi > rhsHi;
    return lhsLo > rhsLo;
}

RastanScoreboardInitPlan Rastan_BuildScoreboardInitPlan(
    const RastanScoreboardState *state,
    uint16_t entryC035)
{
    RastanScoreboardInitPlan p = {0};
    uint16_t p1Style;
    uint16_t p2Style;

    p.entryC035 = entryC035;
    p.maskedC035 = (uint16_t)(entryC035 & 0xFFE7u);
    p.restoredC035 = entryC035;
    p.scbStart = RAST_SCOREBOARD_SCB_START;
    p.scbWord = RAST_SCOREBOARD_SCB_WORD;
    p.scbWordCount = RAST_SCOREBOARD_SCB_WORDS;

    p.p1HeaderX = RAST_SCOREBOARD_P1_HEADER_X;
    p.highHeaderX = RAST_SCOREBOARD_HIGH_HEADER_X;
    p.p2HeaderX = RAST_SCOREBOARD_P2_HEADER_X;
    p.headerY = RAST_SCOREBOARD_HEADER_Y;
    p.p1HeaderStyle = RAST_SCOREBOARD_HEADER_STYLE;
    p.highHeaderStyle = RAST_SCOREBOARD_HIGH_HEADER_STYLE;
    p.p2HeaderStyle = RAST_SCOREBOARD_HEADER_STYLE;

    p1Style = (state != 0 && state->currentPlayer != 0u)
        ? RAST_SCOREBOARD_INACTIVE_STYLE
        : RAST_SCOREBOARD_ACTIVE_STYLE;
    p2Style = (uint16_t)(p1Style ^ 0xCCCCu);

    p.p1 = make_field(
        RAST_SCOREBOARD_P1_STATIC_X,
        p1Style,
        (state != 0) ? state->p1ScoreLo : 0u);
    p.p2 = make_field(
        RAST_SCOREBOARD_P2_STATIC_X,
        p2Style,
        (state != 0) ? state->p2ScoreLo : 0u);
    p.high = make_field(
        RAST_SCOREBOARD_HIGH_STATIC_X,
        RAST_SCOREBOARD_ACTIVE_STYLE,
        (state != 0) ? state->highScoreLo : 0u);

    p.cacheInvalidateLo = 0xFFFFu;
    p.cacheInvalidateHi = 0xFFFFu;
    p.forceRefresh3635 = true;
    return p;
}

RastanScoreboardRefreshResult Rastan_ScoreboardRefresh(
    RastanScoreboardState *state)
{
    RastanScoreboardRefreshResult r = {0};

    if (state == 0)
        return r;

    if (state->activeScoreLo == state->cachedScoreLo &&
        state->activeScoreHi == state->cachedScoreHi)
        return r;

    state->cachedScoreLo = state->activeScoreLo;
    state->cachedScoreHi = state->activeScoreHi;

    r.activeRedraw = true;
    r.active = make_field(
        (state->currentPlayer == 0u)
            ? RAST_SCOREBOARD_P1_LIVE_X
            : RAST_SCOREBOARD_P2_LIVE_X,
        RAST_SCOREBOARD_ACTIVE_STYLE,
        state->activeScoreLo);

    if (score32_greater(
            state->activeScoreLo, state->activeScoreHi,
            state->highScoreLo, state->highScoreHi)) {
        state->highScoreLo = state->activeScoreLo;
        state->highScoreHi = state->activeScoreHi;
        r.highScorePromoted = true;
        r.highScoreRedraw = true;
        r.high = make_field(
            RAST_SCOREBOARD_HIGH_LIVE_X,
            RAST_SCOREBOARD_ACTIVE_STYLE,
            state->activeScoreLo);
    }

    return r;
}

enum
{
    RAST_SCOREBOARD_C035 = 0xE0C035u,
    RAST_SCOREBOARD_P1_HEADER_TEXT = 0x1609u,
    RAST_SCOREBOARD_HIGH_HEADER_TEXT = 0x1612u,
    RAST_SCOREBOARD_P2_HEADER_TEXT = 0x161Du,
    RAST_SCOREBOARD_SUFFIX_00_TEXT = 0x162Fu,
    RAST_SCOREBOARD_PREFIX_0_TEXT = 0x1632u,
    RAST_SCOREBOARD_NUMERIC_BUFFER = 0xD194u
};

static bool scoreboard_io_valid(const RastanScoreboardIo *io)
{
    return io != 0 && io->read8 != 0 && io->write8 != 0;
}

static uint16_t scoreboard_read16(
    const RastanScoreboardIo *io,
    uint32_t address)
{
    uint16_t lo = io->read8(address, io->user);
    uint16_t hi = io->read8(address + 1u, io->user);
    return (uint16_t)(lo | (uint16_t)(hi << 8));
}

static void scoreboard_write16(
    const RastanScoreboardIo *io,
    uint32_t address,
    uint16_t value)
{
    io->write8(address, (uint8_t)(value & 0x00FFu), io->user);
    io->write8(address + 1u, (uint8_t)(value >> 8), io->user);
}

static RastanScoreboardState scoreboard_load_state(
    const RastanScoreboardIo *io)
{
    RastanScoreboardState s;
    s.currentPlayer = scoreboard_read16(io, 0x022A3Du);
    s.p1ScoreLo = scoreboard_read16(io, 0x022A3Fu);
    s.p1ScoreHi = scoreboard_read16(io, 0x022A41u);
    s.p2ScoreLo = scoreboard_read16(io, 0x022A43u);
    s.p2ScoreHi = scoreboard_read16(io, 0x022A45u);
    s.activeScoreLo = scoreboard_read16(io, 0x00005Cu);
    s.activeScoreHi = scoreboard_read16(io, 0x00005Eu);
    s.cachedScoreLo = scoreboard_read16(io, 0x000058u);
    s.cachedScoreHi = scoreboard_read16(io, 0x00005Au);
    s.highScoreLo = scoreboard_read16(io, 0x000060u);
    s.highScoreHi = scoreboard_read16(io, 0x000062u);
    return s;
}

static void scoreboard_store_live_state(
    const RastanScoreboardIo *io,
    const RastanScoreboardState *s)
{
    scoreboard_write16(io, 0x000058u, s->cachedScoreLo);
    scoreboard_write16(io, 0x00005Au, s->cachedScoreHi);
    scoreboard_write16(io, 0x000060u, s->highScoreLo);
    scoreboard_write16(io, 0x000062u, s->highScoreHi);
}

static bool scoreboard_render_counted(
    const RastanScoreboardIo *io,
    uint16_t sourceAddress,
    uint16_t *x,
    uint16_t y,
    uint16_t style)
{
    RastanTextRendererIo textIo;
    textIo.read8 = io->read8;
    textIo.write8 = io->write8;
    textIo.user = io->user;
    return Rastan_TextRenderCounted(&textIo, sourceAddress, x, y, style);
}

static bool scoreboard_render_numeric_only(
    const RastanScoreboardIo *io,
    const RastanScoreboardDrawField *field)
{
    RastanNumericText text;
    uint16_t x;
    unsigned i;

    if (field == 0 || !Rastan_FormatU16(field->valueWord, field->digitWidthArg, &text))
        return false;

    io->write8(0x020000u + RAST_SCOREBOARD_NUMERIC_BUFFER, text.length, io->user);
    for (i = 0u; i < text.length; ++i)
    {
        io->write8(
            0x020000u + RAST_SCOREBOARD_NUMERIC_BUFFER + 1u + i,
            text.text[i],
            io->user);
    }

    x = field->x;
    return scoreboard_render_counted(
        io,
        RAST_SCOREBOARD_NUMERIC_BUFFER,
        &x,
        field->y,
        field->style);
}

static bool scoreboard_render_static_score(
    const RastanScoreboardIo *io,
    const RastanScoreboardDrawField *field)
{
    uint16_t x;

    if (field == 0)
        return false;
    x = field->x;
    if (!scoreboard_render_counted(
            io,
            RAST_SCOREBOARD_PREFIX_0_TEXT,
            &x,
            field->y,
            field->style))
        return false;

    {
        RastanScoreboardDrawField numeric = *field;
        numeric.x = x;
        if (!scoreboard_render_numeric_only(io, &numeric))
            return false;
        x = (uint16_t)(x + 4u * (field->digitWidthArg & 0x00FFu));
    }

    return scoreboard_render_counted(
        io,
        RAST_SCOREBOARD_SUFFIX_00_TEXT,
        &x,
        field->y,
        field->style);
}

bool Rastan_ScoreboardInitializeExecute(
    const RastanScoreboardIo *io)
{
    RastanScoreboardState state;
    RastanScoreboardInitPlan plan;
    RastanScoreboardRefreshResult refresh;
    uint16_t entryC035;
    uint16_t x;
    uint32_t address;

    if (!scoreboard_io_valid(io))
        return false;

    state = scoreboard_load_state(io);
    entryC035 = scoreboard_read16(io, RAST_SCOREBOARD_C035);
    plan = Rastan_BuildScoreboardInitPlan(&state, entryC035);

    scoreboard_write16(io, RAST_SCOREBOARD_C035, plan.maskedC035);
    for (address = 0x012000u; address <= 0x019FFFu; ++address)
        io->write8(address, 0u, io->user);
    for (address = 0x019D18u; address <= 0x019DC7u; ++address)
        io->write8(address, 0x01u, io->user);
    scoreboard_write16(io, RAST_SCOREBOARD_C035, plan.restoredC035);

    /* Retail saves/masks C035 again around the text/score presentation body. */
    scoreboard_write16(io, RAST_SCOREBOARD_C035, plan.maskedC035);

    x = plan.p1HeaderX;
    if (!scoreboard_render_counted(io, RAST_SCOREBOARD_P1_HEADER_TEXT,
                                   &x, plan.headerY, plan.p1HeaderStyle))
        goto fail;
    x = plan.highHeaderX;
    if (!scoreboard_render_counted(io, RAST_SCOREBOARD_HIGH_HEADER_TEXT,
                                   &x, plan.headerY, plan.highHeaderStyle))
        goto fail;
    x = plan.p2HeaderX;
    if (!scoreboard_render_counted(io, RAST_SCOREBOARD_P2_HEADER_TEXT,
                                   &x, plan.headerY, plan.p2HeaderStyle))
        goto fail;

    if (!scoreboard_render_static_score(io, &plan.p1) ||
        !scoreboard_render_static_score(io, &plan.p2) ||
        !scoreboard_render_static_score(io, &plan.high))
        goto fail;

    state.cachedScoreLo = plan.cacheInvalidateLo;
    state.cachedScoreHi = plan.cacheInvalidateHi;
    scoreboard_write16(io, 0x000058u, state.cachedScoreLo);
    scoreboard_write16(io, 0x00005Au, state.cachedScoreHi);

    refresh = Rastan_ScoreboardRefresh(&state);
    if (refresh.activeRedraw && !scoreboard_render_numeric_only(io, &refresh.active))
        goto fail;
    if (refresh.highScoreRedraw && !scoreboard_render_numeric_only(io, &refresh.high))
        goto fail;

    scoreboard_store_live_state(io, &state);
    scoreboard_write16(io, RAST_SCOREBOARD_C035, plan.restoredC035);
    return true;

fail:
    scoreboard_write16(io, RAST_SCOREBOARD_C035, plan.restoredC035);
    return false;
}

