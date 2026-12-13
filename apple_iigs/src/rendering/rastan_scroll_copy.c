/*
 CeimGS - Scrolling screen copy

 Reconstruct native scrolling screen transfer operations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_scroll_copy.h"

#include <string.h>

static int live_vertical_size(uint16_t size)
{
    return size >= 1u && size <= RASTAN_SCROLL_COPY_MAX_VERTICAL;
}

RastanScrollCopyResult Rastan_ScrollCopyResolve(
    uint16_t target,
    uint16_t size,
    RastanScrollCopyVector *vector)
{
    int16_t dx = 0;
    int16_t dy = 0;

    if (vector == NULL)
    {
        return RASTAN_SCROLL_COPY_INVALID_ARGUMENT;
    }

    switch (target)
    {
        case RASTAN_SCROLL_TARGET_LEFT2:
            dx = 2;
            break;
        case RASTAN_SCROLL_TARGET_LEFT4:
            dx = 4;
            break;
        case RASTAN_SCROLL_TARGET_RIGHT2:
            dx = -2;
            break;
        case RASTAN_SCROLL_TARGET_RIGHT4:
            dx = -4;
            break;

        case RASTAN_SCROLL_TARGET_UP:
            if (!live_vertical_size(size))
            {
                return RASTAN_SCROLL_COPY_INVALID_SIZE;
            }
            dy = (int16_t)size;
            break;

        case RASTAN_SCROLL_TARGET_BLIT_DOWN:
            if (size > RASTAN_SCROLL_COPY_MAX_VERTICAL)
            {
                return RASTAN_SCROLL_COPY_INVALID_SIZE;
            }
            dy = -(int16_t)size;
            break;

        case RASTAN_SCROLL_TARGET_DOWN_LEFT4:
            if (!live_vertical_size(size))
            {
                return RASTAN_SCROLL_COPY_INVALID_SIZE;
            }
            dx = 4;
            dy = -(int16_t)size;
            break;
        case RASTAN_SCROLL_TARGET_UP_LEFT4:
            if (!live_vertical_size(size))
            {
                return RASTAN_SCROLL_COPY_INVALID_SIZE;
            }
            dx = 4;
            dy = (int16_t)size;
            break;
        case RASTAN_SCROLL_TARGET_DOWN_RIGHT4:
            if (!live_vertical_size(size))
            {
                return RASTAN_SCROLL_COPY_INVALID_SIZE;
            }
            dx = -4;
            dy = -(int16_t)size;
            break;
        case RASTAN_SCROLL_TARGET_UP_RIGHT4:
            if (!live_vertical_size(size))
            {
                return RASTAN_SCROLL_COPY_INVALID_SIZE;
            }
            dx = -4;
            dy = (int16_t)size;
            break;

        case RASTAN_SCROLL_TARGET_DOWN_LEFT2:
            if (!live_vertical_size(size))
            {
                return RASTAN_SCROLL_COPY_INVALID_SIZE;
            }
            dx = 2;
            dy = -(int16_t)size;
            break;
        case RASTAN_SCROLL_TARGET_UP_LEFT2:
            if (!live_vertical_size(size))
            {
                return RASTAN_SCROLL_COPY_INVALID_SIZE;
            }
            dx = 2;
            dy = (int16_t)size;
            break;
        case RASTAN_SCROLL_TARGET_DOWN_RIGHT2:
            if (!live_vertical_size(size))
            {
                return RASTAN_SCROLL_COPY_INVALID_SIZE;
            }
            dx = -2;
            dy = -(int16_t)size;
            break;
        case RASTAN_SCROLL_TARGET_UP_RIGHT2:
            if (!live_vertical_size(size))
            {
                return RASTAN_SCROLL_COPY_INVALID_SIZE;
            }
            dx = -2;
            dy = (int16_t)size;
            break;

        default:
            return RASTAN_SCROLL_COPY_INVALID_TARGET;
    }

    /* These deltas address the source relative to the destination.
     * Their signs describe where to read, not where the visible image
     * moves; horizontal offsets are packed-screen bytes. */
    vector->dxBytes = dx;
    vector->dyRows = dy;
    return RASTAN_SCROLL_COPY_OK;
}

RastanScrollCopyResult Rastan_ScrollCopyExecute(
    RastanScrollCopyState *state,
    uint16_t target,
    uint16_t size)
{
    RastanScrollCopyVector vector;
    RastanScrollCopyResult result;
    int row;
    int firstRow;
    int endRow;
    int step;

    if (state == NULL || state->screen == NULL ||
        state->screenSize < RASTAN_SCROLL_COPY_SCREEN_SIZE) {
        return RASTAN_SCROLL_COPY_INVALID_ARGUMENT;
    }

    result = Rastan_ScrollCopyResolve(target, size, &vector);
    if (result != RASTAN_SCROLL_COPY_OK)
    {
        return result;
    }

    /* $03:6D1F with A=0 is BLITSCRN: hardware shadow synchronization only. */
    if (vector.dxBytes == 0 && vector.dyRows == 0)
    {
        return RASTAN_SCROLL_COPY_OK;
    }

    /*
     * The released viewport is 128 bytes by 160 rows at $2F10 with a 160-byte
     * stride.  Source address = destination + dy*160 + dx.  Pick the vertical
     * traversal direction so overlapping source rows are never destroyed.
     * memmove provides the corresponding overlap guarantee within each row.
     */
    if (vector.dyRows < 0)
    {
        firstRow = RASTAN_SCROLL_COPY_VIEW_ROWS - 1;
        endRow = -1;
        step = -1;
    }
    else
    {
        firstRow = 0;
        endRow = RASTAN_SCROLL_COPY_VIEW_ROWS;
        step = 1;
    }

    for (row = firstRow; row != endRow; row += step)
    {
        const int32_t destination =
            (int32_t)RASTAN_SCROLL_COPY_VIEW_START +
            (int32_t)row * RASTAN_SCROLL_COPY_STRIDE;
        const int32_t source =
            destination +
            (int32_t)vector.dyRows * RASTAN_SCROLL_COPY_STRIDE +
            (int32_t)vector.dxBytes;

        /* Commercial live vectors remain inside the 64-KiB logical screen. */
        if (source < 0 ||
            source + RASTAN_SCROLL_COPY_VIEW_WIDTH >
                RASTAN_SCROLL_COPY_SCREEN_SIZE) {
            return RASTAN_SCROLL_COPY_INVALID_SIZE;
        }

        memmove(state->screen + (size_t)destination,
                state->screen + (size_t)source,
                RASTAN_SCROLL_COPY_VIEW_WIDTH);
    }

    return RASTAN_SCROLL_COPY_OK;
}
