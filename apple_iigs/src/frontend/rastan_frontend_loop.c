/*
 CeimGS - Frontend sequence control

 Coordinate native frontend phases and transitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_frontend_loop.h"

void Rastan_FrontendRepeatEntry(RastanFrontendState *state)
{
    if (state == 0)
        return;

    /* $00AB LDA $E0:C035 / AND #$FFE7 / STA $E0:C035. */
    state->c035 &= 0xFFE7u;
    state->nextPc = RAST_FRONTEND_REPEAT_PC;
}

RastanFrontendWaitRoute Rastan_FrontendRouteAfterWait(bool carrySet)
{
    /* $00BF BCC $00C6; Carry set takes direct $1527 scoreboard path. */
    return carrySet ? RAST_FRONTEND_WAIT_INPUT_SCOREBOARD
                    : RAST_FRONTEND_WAIT_TIMEOUT_TITLE_STORY;
}

RastanFrontendMenuResult Rastan_FrontendApplyMenuInput(
    RastanFrontendState *state,
    const RastanFrontendMenuInput *input)
{
    uint16_t key;

    if (state == 0 || input == 0)
        return RAST_FRONTEND_MENU_WAIT;

    /*
     * $03DC preloads A=$00B1 before testing final joystick word $2A9D.
     * Any nonzero joystick result therefore joins the player conversion as '1'.
     */
    if (input->joystickWord != 0u)
    {
        state->playerMode = RAST_FRONTEND_ONE_PLAYER;
        return RAST_FRONTEND_MENU_START;
    }

    if (!input->keyboardPending)
        return RAST_FRONTEND_MENU_WAIT;

    key = input->keyboardByte;

    /* Final accepted high-bit digit range is half-open: $B1 <= key < $B3. */
    if (key >= 0x00B1u && key < 0x00B3u)
    {
        state->playerMode = (uint16_t)((key & 0x000Fu) - 1u);
        return RAST_FRONTEND_MENU_START;
    }

    /*
     * J/K selector:
     *   (key & $DE) == $CA accepts high-bit J/K;
     *   ASL / AND #2 maps J->$0000, K->$0002.
     */
    if ((key & 0x00DEu) == 0x00CAu)
    {
        state->inputDeviceOffset = (uint16_t)((key << 1) & 0x0002u);
        return RAST_FRONTEND_MENU_DEVICE_CHANGED;
    }

    return RAST_FRONTEND_MENU_WAIT;
}

bool Rastan_FrontendPatchControlTarget(RastanFrontendState *state)
{
    static const uint16_t kHandlerByOffset[2] = {
        RAST_FRONTEND_JOYSTICK_HANDLER,
        RAST_FRONTEND_KEYBOARD_HANDLER
    };
    uint16_t index;

    if (state == 0)
        return false;

    /* Retail table is exactly two words at $00DF..$00E2, indexed by 0/2. */
    if ((state->inputDeviceOffset & 1u) != 0u || state->inputDeviceOffset > 2u)
        return false;

    index = (uint16_t)(state->inputDeviceOffset >> 1);
    state->controlTarget = kHandlerByOffset[index];
    return true;
}

void Rastan_FrontendPrepareSession(RastanFrontendState *state)
{
    if (state == 0)
        return;

    state->dpC0 = 0xFFFFu;
    state->nextPc = RAST_FRONTEND_SESSION_PC;
}

void Rastan_FrontendSessionReturned(RastanFrontendState *state)
{
    if (state == 0)
        return;

    state->nextPc = RAST_FRONTEND_REPEAT_PC;
}
