/*
 CeimGS - Player health status

 Reconstruct health state and its display-related updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_health_status.h"

#include <string.h>

static const uint32_t kHealthRowBase[RASTAN_HEALTH_BAR_ROWS] = {
    UINT32_C(0xE19780), UINT32_C(0xE19820), UINT32_C(0xE198C0), UINT32_C(0xE19A00),
    UINT32_C(0xE19AA0), UINT32_C(0xE19960), UINT32_C(0xE19B40), UINT32_C(0xE19BE0)
};

static const uint16_t kFilledWord[RASTAN_HEALTH_BAR_ROWS] = {
    UINT16_C(0xA6A6), UINT16_C(0x2626), UINT16_C(0x1111), UINT16_C(0x1111),
    UINT16_C(0x1111), UINT16_C(0x8888), UINT16_C(0x2222), UINT16_C(0xAAAA)
};

static const uint16_t kEmptyWord[RASTAN_HEALTH_BAR_ROWS] = {
    UINT16_C(0xB6B6), UINT16_C(0x5656), UINT16_C(0x6666), UINT16_C(0x6666),
    UINT16_C(0x6666), UINT16_C(0x7777), UINT16_C(0x5555), UINT16_C(0xBBBB)
};

static void append_write(
    RastanHealthBarPlan *plan,
    uint32_t address24,
    uint16_t value,
    uint8_t width)
{
    RastanHealthBarWrite *w;
    if (plan->writeCount >= RASTAN_HEALTH_BAR_MAX_WRITES)
    {
        plan->valid = false;
        return;
    }
    w = &plan->writes[plan->writeCount++];
    w->address24 = address24;
    w->value = value;
    w->width = width;
}

static void append_row_set(
    RastanHealthBarPlan *plan,
    uint16_t x,
    const uint16_t words[RASTAN_HEALTH_BAR_ROWS],
    uint8_t width)
{
    size_t row;
    for (row = 0; row < RASTAN_HEALTH_BAR_ROWS; ++row)
    {
        append_write(
            plan,
            kHealthRowBase[row] + x,
            width == 1u ? (uint16_t)(words[row] & 0x00FFu) : words[row],
            width);
    }
}

static void build_health_writes(uint16_t displayedHealth, RastanHealthBarPlan *plan)
{
    uint16_t x = displayedHealth;

    /* Commercial health is 0..48. Reject only impossible host input so the
     * fixed-size exact-write plan cannot be overrun. */
    if (displayedHealth > RASTAN_HEALTH_MAX)
    {
        plan->valid = false;
        return;
    }

    /* $1827: predecrement by two, then write filled word pairs descending. */
    for (;;)
    {
        x = (uint16_t)(x - 2u);
        if ((x & 0x8000u) != 0u)
            break;
        append_row_set(plan, x, kFilledWord, 2u);
        if (!plan->valid)
            return;
    }

    /* $185F: -2 means an even filled extent; -1 gets one 8-bit filled edge. */
    if (x != UINT16_C(0xFFFE))
        append_row_set(plan, 0u, kFilledWord, 1u);

    /* $1894: retail reloads current health and fills the remainder upward. */
    x = displayedHealth;
    while (x < 47u)
    {
        append_row_set(plan, x, kEmptyWord, 2u);
        if (!plan->valid)
            return;
        x = (uint16_t)(x + 2u);
    }
    if (x == 47u)
        append_row_set(plan, 47u, kEmptyWord, 1u);
}

void Rastan_HealthBarStep(
    RastanHealthStatusState *state,
    uint16_t frameCounter,
    RastanHealthBarPlan *plan)
{
    bool blank = false;
    uint16_t displayed;

    if (plan != NULL)
        memset(plan, 0, sizeof(*plan));
    if (state == NULL || plan == NULL)
        return;

    plan->valid = true;
    plan->logicalHealth = state->health;

    if (state->health == state->healthCache)
    {
        if (state->health >= 8u)
            return;
        /* $1811 LDA $44 / LSR: original bit0 selects the blank frame. */
        blank = (frameCounter & 1u) != 0u;
    }
    else
    {
        /* $1825 stores the changed health once before the drawing loop. */
        state->healthCache = state->health;
    }

    displayed = blank ? 0u : state->health;
    plan->redraw = true;
    plan->lowHealthBlankFlash = blank;
    plan->displayedHealth = displayed;
    build_health_writes(displayed, plan);
}

void Rastan_HealthStatusStep(
    RastanHealthStatusState *state,
    uint16_t frameCounter,
    RastanHealthStatusOutput *output)
{
    RastanHealthStatusOutput local;
    uint16_t v;

    if (state == NULL)
        return;
    if (output == NULL)
        output = &local;
    memset(output, 0, sizeof(*output));

    output->pulseStateBefore = state->pulseState;

    /* $359D: health first, then the already-proven $3635 scoreboard owner. */
    Rastan_HealthBarStep(state, frameCounter, &output->healthBar);
    output->scoreboard = Rastan_ScoreboardRefresh(&state->scoreboard);

    /* $35A3..$35AA: pulse owner runs only when lowByte(DP $9E)==0. */
    if ((state->pulseState & 0x00FFu) == 0u)
    {
        output->pulseBlit.emitted = true;
        output->pulseBlit.destinationAddress24 = RASTAN_HEALTH_PULSE_DST;
        output->pulseBlit.rows = 16u;
        output->pulseBlit.bytesPerRow = 8u;
        output->pulseBlit.sourceStride = 8u;
        output->pulseBlit.destinationStride = 0x00A0u;
        output->pulseBlit.c068Mask = RASTAN_HEALTH_PULSE_C068_MASK;

        if (state->pulseState == 0u)
        {
            state->pulseState = (uint16_t)(
                UINT16_C(0xFF00) |
                (uint16_t)((state->health >> 1) + 3u));
            output->pulseBlit.sourceAddress24 = RASTAN_HEALTH_PULSE_ART_A;
        }
        else
        {
            state->pulseState = 3u;
            output->pulseBlit.sourceAddress24 = RASTAN_HEALTH_PULSE_ART_B;
        }

        /* $35D1..$35E7 exact dynamic Pass51 request. */
        v = (uint16_t)(UINT16_C(0x00FF) - state->health);
        output->waveRequest.emitted = true;
        output->waveRequest.a = RASTAN_HEALTH_WAVE_A;
        output->waveRequest.x = (uint16_t)(v | (uint16_t)((v << 8) | (v >> 8)));
        output->waveRequest.y = RASTAN_HEALTH_WAVE_Y;
    }

    /* $35AD DEC $9E executes on every normal frame after optional pulse. */
    state->pulseState = (uint16_t)(state->pulseState - 1u);
    output->pulseStateAfter = state->pulseState;
}
