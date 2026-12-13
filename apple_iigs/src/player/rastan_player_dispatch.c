/*
 CeimGS - Player action dispatch

 Route player action states to the corresponding reconstructed handlers.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_dispatch.h"

static const uint16_t kActionHandlerOffset[RASTAN_PLAYER_ACTION_COUNT] = {
    0x8D3Au, 0x8D57u, 0x8DC3u, 0x8F1Du,
    0x8E21u, 0x8FA0u, 0x901Bu, 0x9161u,
    0x91B4u, 0x9322u, 0x93B5u, 0x93D2u,
    0x9398u, 0x93EFu, 0x94A0u, 0x928Au,
    0x92CDu
};

uint16_t Rastan_PlayerActionHandlerOffset(uint16_t action1)
{
    if ((action1 & 1u) != 0u)
        return 0u;
    if (action1 >= (RASTAN_PLAYER_ACTION_COUNT * 2u))
        return 0u;
    return kActionHandlerOffset[action1 >> 1];
}

RastanPlayerPreludeResult Rastan_PlayerPrelude(
    const RastanPlayerPreludeState *state)
{
    RastanPlayerPreludeResult out = {0};
    uint16_t input = 0u;
    uint16_t face;
    uint16_t faceChange = 0u;
    int16_t a8;

    if (!state)
        return out;

    a8 = state->rawA8;
    out.weaponSelector = state->weaponSelector;

    /* $8B9E: only nonnegative $A8 participates in countdown. */
    if (a8 >= 0)
    {
        a8 = (int16_t)((uint16_t)a8 - 1u);
        if (a8 == 0)
        {
            out.weaponSelector = 0u;
            a8 = (int16_t)((uint16_t)a8 - 1u);
        }
    }
    out.rawA8 = a8;

    out.buttonStatus = state->buttonStatus;
    out.scrollType = 0u;

    face = state->face;

    /* Horizontal paddle: <32 left, 32..63 neutral, >=64 right. */
    if (state->paddleHorizontal < RASTAN_PADDLE_LOW_THRESHOLD)
    {
        input = RASTAN_INPUT_LEFT;
        if ((face & RASTAN_FACE_RIGHT) != 0u)
            faceChange = 0xFFFFu; /* DEC from cleared word. */
        face = 0u;
    }
    else if (state->paddleHorizontal >= RASTAN_PADDLE_HIGH_THRESHOLD)
    {
        input = RASTAN_INPUT_RIGHT;
        if ((face & RASTAN_FACE_RIGHT) == 0u)
            faceChange = 0xFFFFu;
        face = RASTAN_FACE_RIGHT;
    }

    /* Vertical paddle uses the same 32/64 thresholds. */
    if (state->paddleVertical < RASTAN_PADDLE_LOW_THRESHOLD)
        input |= RASTAN_INPUT_UP;
    else if (state->paddleVertical >= RASTAN_PADDLE_HIGH_THRESHOLD)
        input |= RASTAN_INPUT_DOWN;

    out.inputWord = input;
    out.faceChangeWord = faceChange;
    out.face = face;

    /* External object/contact deltas are applied before action dispatch. */
    out.posX = (uint16_t)(state->posX + (uint16_t)state->rawA0);
    out.posY = (uint16_t)(state->posY + (uint16_t)state->rawA2);

    /* Negative raw $A4 overrides Y with raw $A6 - 25. */
    if (state->rawA4 < 0)
        out.posY = (uint16_t)(state->rawA6 - 25u);

    out.action1 = state->action1;
    out.actionHandlerOffset = Rastan_PlayerActionHandlerOffset(state->action1);
    out.actionDispatchValid = out.actionHandlerOffset != 0u;

    /* Shipping clears these immediately after the indirect JSR returns. */
    out.rawA0After = 0;
    out.rawA2After = 0;
    out.rawA4After = 0;
    return out;
}
