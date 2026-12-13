/*
 CeimGS - Fullscreen viewport

 Aspect-preserving placement of the native game image in the display area.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_FULLSCREEN_VIEWPORT_H
#define CEIMGS_FULLSCREEN_VIEWPORT_H

#include <stdint.h>

/* Presentation-only: fit the original 320x200 game image in a client area.
 * Preserve its existing 8:5 windowed pixel ratio, leaving black side/top bars
 * on wider or taller fullscreen monitors. No engine coordinates are changed. */
typedef struct CeimGSFullscreenViewport
{
    int x;
    int y;
    int width;
    int height;
} CeimGSFullscreenViewport;

static inline CeimGSFullscreenViewport CeimGS_FullscreenViewport(int clientWidth,
    int clientHeight)
{
    CeimGSFullscreenViewport viewport = {0, 0, 0, 0};

    if (clientWidth <= 0 || clientHeight <= 0)
        return viewport;

    if ((int64_t)clientWidth * 200 > (int64_t)clientHeight * 320)
    {
        viewport.height = clientHeight;
        viewport.width = (int)((int64_t)clientHeight * 320 / 200);
    }
    else
    {
        viewport.width = clientWidth;
        viewport.height = (int)((int64_t)clientWidth * 200 / 320);
    }

    viewport.x = (clientWidth - viewport.width) / 2;
    viewport.y = (clientHeight - viewport.height) / 2;

    return viewport;
}

/* Consecutive integer tiers, bounded only by available client space.
 * Zero means no native tier fits. */
static inline int CeimGS_WindowedFitScale(int width, int height)
{
    int scale;

    if (width < 320 || height < 200)
        return 0;

    scale = width / 320;

    if (height / 200 < scale)
        scale = height / 200;

    return scale;
}

typedef enum CeimGSSizingAxis
{
    CEIMGS_SIZE_BOTH,
    CEIMGS_SIZE_WIDTH,
    CEIMGS_SIZE_HEIGHT
} CeimGSSizingAxis;

/* Nearest allowed tier. Side drags use their own axis; corner drags use
 * the average of the two proposed scales, with ties selecting the larger. */
static inline int CeimGS_WindowedSnapScale(int width, int height,
    int maximum, CeimGSSizingAxis axis)
{
    int64_t score;
    int scale;

    if (axis == CEIMGS_SIZE_WIDTH)
        score = (int64_t)width * 400;
    else if (axis == CEIMGS_SIZE_HEIGHT)
        score = (int64_t)height * 640;
    else
        score = (int64_t)width * 200 + (int64_t)height * 320;

    /* A unit of scale is 128000; halfway ties round up. */
    if (maximum < 1)
        maximum = 1;

    if (score < 128000)
        scale = 1;
    else if (score >= (int64_t)maximum * 128000)
        scale = maximum;
    else
        scale = (int)((score + 64000) / 128000);

    return scale > maximum ? maximum : scale;
}

/* Step once; never wrap or exceed the available monitor tier. */
static inline int CeimGS_WindowedStepScale(int current, int maximum, int increase)
{
    if (maximum < 1)
        maximum = 1;

    if (current < 1)
        current = 1;

    if (current > maximum)
        current = maximum;

    if (increase)
    {
        if (current < maximum)
            ++current;
    }
    else if (current > 1)
        --current;

    return current;
}

/* Shared preference: clamp only the effective tier, never the saved value.
 * Sub-native clients retain the existing aspect-fit safety fallback. */
static inline int CeimGS_EffectiveScale(unsigned selected, int width, int height)
{
    int maximum = CeimGS_WindowedFitScale(width, height);

    if (maximum == 0)
        return 0;

    if (selected == 0u)
        return 1;

    return selected > (unsigned)maximum ? maximum : (int)selected;
}

static inline CeimGSFullscreenViewport CeimGS_ScaledViewport(int width, int height, unsigned selected)
{
    int scale = CeimGS_EffectiveScale(selected, width, height);
    CeimGSFullscreenViewport viewport;

    if (scale == 0)
        return CeimGS_FullscreenViewport(width, height);

    viewport.width = 320 * scale;
    viewport.height = 200 * scale;
    viewport.x = (width - viewport.width) / 2;
    viewport.y = (height - viewport.height) / 2;

    return viewport;
}

/* Transient mouse resizing can preview the largest fitting tier. */
static inline CeimGSFullscreenViewport CeimGS_WindowedViewport(int width, int height)
{
    return CeimGS_ScaledViewport(width, height, (unsigned)CeimGS_WindowedFitScale(width, height));
}

#endif
