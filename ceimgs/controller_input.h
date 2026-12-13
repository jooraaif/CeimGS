/*
 CeimGS - Controller input mapping

 Button remapping, press edges and host command selection.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_CONTROLLER_INPUT_H
#define CEIMGS_CONTROLLER_INPUT_H

#include <stdint.h>

/* WinMM button numbers are one-based; driver layout will be operator-tested. */
enum
{
    CEIMGS_PAD_ATTACK = 1u << 0,
    CEIMGS_PAD_JUMP = 1u << 1,
    CEIMGS_PAD_START = 1u << 2,
    CEIMGS_PAD_ESCAPE = 1u << 3
};

/* Remap gameplay buttons only. Keep the physical button sample for
 * device selection and Start/Escape command edges. */
static inline uint32_t CeimGS_PadGameplayButtons(uint32_t buttons, int swap)
{
    if (!swap)
        return buttons;

    const uint32_t actions = buttons & (CEIMGS_PAD_ATTACK | CEIMGS_PAD_JUMP);

    return (buttons & ~(uint32_t)(CEIMGS_PAD_ATTACK | CEIMGS_PAD_JUMP)) |
        ((actions & CEIMGS_PAD_ATTACK) ? CEIMGS_PAD_JUMP : 0u) |
        ((actions & CEIMGS_PAD_JUMP) ? CEIMGS_PAD_ATTACK : 0u);
}

static inline uint32_t CeimGS_PadPressed(uint32_t previous, uint32_t current)
{
    return current & ~previous;
}

/* Return existing host command key, never a new gameplay action.
 * Escape takes priority. Start confirms only through the visible quit menu. */
static inline unsigned CeimGS_PadCommand(uint32_t pressed,
    int running, int demo, int quitPrompt, int quitToWindows, int nameEntry)
{
    if (pressed & CEIMGS_PAD_ESCAPE)
        return 0x1Bu;

    if (!(pressed & CEIMGS_PAD_START))
        return 0u;

    if (quitPrompt)
        return quitToWindows ? 'Y' : 'T';

    if (nameEntry)
        return 0u;

    return running && !demo ? 'P' : '1';
}

/* Ending skip is a host command on a fresh mapped Attack edge, not
 * a gameplay attack sample (which may be held or autofired). */
static inline unsigned CeimGS_PadEndingCommand(uint32_t pressed, int swap, int canSkipEnding)
{
    return canSkipEnding && (CeimGS_PadGameplayButtons(pressed, swap) & CEIMGS_PAD_ATTACK) ?
        0x0Du : 0u;
}

#endif
