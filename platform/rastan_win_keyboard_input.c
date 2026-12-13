/*
 CeimGS - Windows input conversion

 Translate held host controls to native paddle values and button status.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_win_keyboard_input.h"
#include <string.h>

void Rastan_WinKeyboardToRetailSample(uint32_t keys, RastanPlayerMoveInputSample *out)
{
    if (!out)
        return;

    memset(out, 0, sizeof(*out));

    /* Source-backed $02:8B9E thresholds: <32 low, 32..63 neutral, >=64 high.
       Opposing held directions resolve to neutral. */
    out->paddleHorizontal = 48u;
    out->paddleVertical = 48u;

    if ((keys & (RASTAN_WIN_KEY_LEFT | RASTAN_WIN_KEY_RIGHT)) == RASTAN_WIN_KEY_LEFT)
        out->paddleHorizontal = 0u;
    else if ((keys & (RASTAN_WIN_KEY_LEFT | RASTAN_WIN_KEY_RIGHT)) == RASTAN_WIN_KEY_RIGHT)
        out->paddleHorizontal = 80u;

    if ((keys & (RASTAN_WIN_KEY_UP | RASTAN_WIN_KEY_DOWN)) == RASTAN_WIN_KEY_UP)
        out->paddleVertical = 0u;
    else if ((keys & (RASTAN_WIN_KEY_UP | RASTAN_WIN_KEY_DOWN)) == RASTAN_WIN_KEY_DOWN)
        out->paddleVertical = 80u;

    /* Retail $9D31 button word: bit14 jump, bit15 attack. */
    if (keys & RASTAN_WIN_KEY_ACTION)
        out->buttonStatus |= 0x4000u;
    if (keys & RASTAN_WIN_KEY_ATTACK)
        out->buttonStatus |= 0x8000u;
}
