/*
 CeimGS - Ending shape presentation

 Reconstruct ending scene shape selection and drawing.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_end_shapes.h"
#include <string.h>

static void set_call(RastanEndShapeCall *c, uint16_t token, uint16_t selector)
{
    c->token = token;
    c->selector_y = selector;
}

int Rastan_BuildEndShapeA(uint16_t token_base, uint16_t state,
                               RastanEndShapePlan *out)
{
    static const uint16_t token_delta[3] = {1, 2, 3};
    uint16_t index;
    uint16_t next;
    if (!out || state >= 6u)
        return 0;
    memset(out, 0, sizeof(*out));
    out->input_state = state;
    out->call_count = 2;
    set_call(&out->calls[0], token_base, 0x972E);
    index = (uint16_t)((state & 0x0006u) >> 1);
    set_call(&out->calls[1], (uint16_t)(token_base + token_delta[index]), 0x972E);
    next = (uint16_t)(state + 1u);
    if (next >= 6u)
        next = 0;
    out->next_state = next;
    return 1;
}

int Rastan_BuildEndShapeB(uint16_t token_base, uint16_t state,
                               RastanEndShapePlan *out)
{
    static const uint16_t token_delta[4] = {4, 5, 6, 7};
    uint16_t masked;
    uint16_t index;
    if (!out)
        return 0;
    memset(out, 0, sizeof(*out));
    masked = (uint16_t)(state & 0x000Fu);
    index = (uint16_t)((masked >> 2) & 3u);
    out->input_state = state;
    out->call_count = 1;
    set_call(&out->calls[0], (uint16_t)(token_base + token_delta[index]), 0x9729);
    out->next_state = (uint16_t)(masked + 1u);
    return 1;
}

int Rastan_BuildEndShapeSingle(uint16_t token_base, uint16_t token_delta,
                                    RastanEndShapePlan *out)
{
    if (!out)
        return 0;
    memset(out, 0, sizeof(*out));
    out->call_count = 1;
    set_call(&out->calls[0], (uint16_t)(token_base + token_delta), 0x9724);
    return 1;
}

int Rastan_BuildEndShapeTerminalPair(uint16_t token_base,
                                          RastanEndShapePlan *out)
{
    if (!out)
        return 0;
    memset(out, 0, sizeof(*out));
    out->call_count = 2;
    set_call(&out->calls[0], (uint16_t)(token_base + 10u), 0x6524);
    set_call(&out->calls[1], (uint16_t)(token_base + 11u), 0x9724);
    return 1;
}
