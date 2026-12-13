/*
 CeimGS - Visible viewport publication

 Validate independent screen buffers and copy the native gameplay viewport.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_visible_viewport.h"
#include "rastan_scroll_copy.h"

#include <string.h>

/* Host-side uintptr_t range comparison; no subtraction of unrelated pointers. */
static int storage_overlaps(const uint8_t *a, size_t aSize,
                            const uint8_t *b, size_t bSize)
{
    const uintptr_t aa = (uintptr_t)a;
    const uintptr_t bb = (uintptr_t)b;
    if (aa <= bb)
        return (bb - aa) < aSize;
    return (aa - bb) < bSize;
}

RastanVisibleViewportResult Rastan_VisibleViewportValidate(
    const RastanVisibleViewportState *state)
{

    if (state == NULL || state->logicalScreen == NULL ||
        state->visibleBankE1 == NULL ||
        state->logicalSize < RASTAN_SCROLL_COPY_SCREEN_SIZE ||
        state->visibleSize < RASTAN_SCROLL_COPY_SCREEN_SIZE)
        return RASTAN_VISIBLE_VIEWPORT_INVALID_ARGUMENT;

    if (storage_overlaps(state->logicalScreen, state->logicalSize,
                         state->visibleBankE1, state->visibleSize))
        return RASTAN_VISIBLE_VIEWPORT_OVERLAPPING_STORAGE;

    return RASTAN_VISIBLE_VIEWPORT_OK;
}

RastanVisibleViewportResult Rastan_VisibleViewportPublish(
    const RastanVisibleViewportState *state)
{
    size_t row;
    RastanVisibleViewportResult check = Rastan_VisibleViewportValidate(state);
    if (check != RASTAN_VISIBLE_VIEWPORT_OK)
        return check;
    for (row = 0u; row < RASTAN_SCROLL_COPY_VIEW_ROWS; ++row)
    {
        const size_t address = RASTAN_SCROLL_COPY_VIEW_START +
                               row * RASTAN_SCROLL_COPY_STRIDE;
        memcpy(state->visibleBankE1 + address,
               state->logicalScreen + address,
               RASTAN_SCROLL_COPY_VIEW_WIDTH);
    }
    return RASTAN_VISIBLE_VIEWPORT_OK;
}
