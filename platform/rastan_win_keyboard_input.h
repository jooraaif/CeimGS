/*
 CeimGS - Windows input interface

 Host control bitmask and original sampled-input conversion interface.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_WIN_KEYBOARD_INPUT_H
#define RASTAN_WIN_KEYBOARD_INPUT_H
#include <stdint.h>
#include "rastan_player_move.h"

/* Host keyboard/controller bitmask, converted to the original sampled input ABI. */
enum
{
    RASTAN_WIN_KEY_LEFT = 1u,
    RASTAN_WIN_KEY_RIGHT = 2u,
    RASTAN_WIN_KEY_UP = 4u,
    RASTAN_WIN_KEY_DOWN = 8u,
    RASTAN_WIN_KEY_ACTION = 16u
};
#define RASTAN_WIN_KEY_ATTACK (UINT32_C(1) << 5)
#define RASTAN_WIN_KEY_INVULNERABILITY (UINT32_C(1) << 6)
/* Host bits -> exact $02:9D2A sampled input ABI. Not a game-state rewrite. */
void Rastan_WinKeyboardToRetailSample(uint32_t keys, RastanPlayerMoveInputSample *out);
#endif

