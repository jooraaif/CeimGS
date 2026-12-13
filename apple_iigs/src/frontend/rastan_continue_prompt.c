/*
 CeimGS - Continue prompt

 Native continue prompt state, timing and player selection.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_continue_prompt.h"

static void draw_text(const RastanContinuePromptServices *s,
                      uint16_t x, uint16_t y, const char *text)
{
    if (s != 0 && s->drawText != 0)
        s->drawText(x, y, text, s->user);
}

static int16_t read_input(const RastanContinuePromptServices *s)
{
    if (s == 0 || s->currentInputX == 0)
        return 0;
    return s->currentInputX(s->user);
}

void Rastan_ContinueBegin(
    RastanContinuePromptState *state,
    uint16_t incomingC035,
    uint16_t credits,
    const RastanContinuePromptServices *services)
{
    if (state == 0)
        return;

    state->savedC035 = incomingC035;
    state->c035 = (uint16_t)(incomingC035 & 0xFFE7u);
    state->textStyle = 0xEEEEu;
    state->countdown = RASTAN_CONTINUE_START_VALUE;
    state->pacingCounter = RASTAN_CONTINUE_CYCLES_PER_VALUE;
    state->creditGlyph = (uint8_t)((uint8_t)credits | 0xB0u);
    state->checkedCycles = 0u;
    state->inputCalls = 0u;
    state->active = true;

    if (services != 0 && services->partialPageClear298D != 0)
        services->partialPageClear298D(services->user);
    if (services != 0 && services->presentThrone0B0B != 0)
        services->presentThrone0B0B(RASTAN_CONTINUE_THRONE_X,
                                    RASTAN_CONTINUE_THRONE_Y,
                                    services->user);

    draw_text(services, 0x0030u, 0x0020u, "TO CONTINUE GAME,");
    draw_text(services, 0x0038u, 0x0030u, "PRESS ATTACK");
    draw_text(services, 0x0018u, 0x00A8u, "TIME");
    draw_text(services, 0x0068u, 0x00A8u, "CREDITS 0");

    if (services != 0 && services->publishShadowPalette != 0)
        services->publishShadowPalette(RASTAN_CONTINUE_PALETTE_SOURCE,
                                       RASTAN_CONTINUE_PALETTE_DEST,
                                       RASTAN_CONTINUE_PALETTE_BYTES,
                                       services->user);

    if (services != 0 && services->drawCountdown != 0)
        services->drawCountdown(10u, 0x002Cu, 0x00A8u, services->user);

    if (services != 0 && services->primeInput1EF7 != 0)
        services->primeInput1EF7(services->user);
    (void)read_input(services); /* retail result-ignored priming input call */
    ++state->inputCalls;

}

RastanContinueStepResult Rastan_ContinueStep(RastanContinuePromptState *state,
    const RastanContinuePromptServices *services)
{
    RastanContinueStepResult result = RAST_CONTINUE_PENDING;
    if (state == 0 || !state->active)
        return RAST_CONTINUE_TIMEOUT;
    /* One original $C018-paced checked cycle; retain the ignored prime read
     * in Begin and all 11*60 checked cycles of $0876. */
    if (services != 0 && services->paceC018 != 0)
        services->paceC018(services->user);
    ++state->checkedCycles;
    ++state->inputCalls;
    if (read_input(services) < 0)
        result = RAST_CONTINUE_ACCEPTED;
    else if (--state->pacingCounter == 0u)
    {
        if (state->countdown == 0u)
            result = RAST_CONTINUE_TIMEOUT;
        else
        {
            --state->countdown;
            state->pacingCounter = RASTAN_CONTINUE_CYCLES_PER_VALUE;
            if (services != 0 && services->drawCountdown != 0)
                services->drawCountdown(state->countdown, 0x2Cu, 0xA8u, services->user);
        }
    }
    if (result != RAST_CONTINUE_PENDING)
    {
        state->c035 = state->savedC035;
        state->textStyle = 0xFFFFu;
        state->countdown = 0u;
        state->pacingCounter = 0u;
        state->active = false;
    }
    return result;
}

bool Rastan_ContinuePrompt0876(RastanContinuePromptState *state, uint16_t c035,
    uint16_t credits, const RastanContinuePromptServices *services)
{
    RastanContinueStepResult result;
    if (state == 0)
        return false;
    Rastan_ContinueBegin(state, c035, credits, services);
    do { result = Rastan_ContinueStep(state, services); } while (result == RAST_CONTINUE_PENDING);
    return result == RAST_CONTINUE_ACCEPTED;
}
