/*
 CeimGS - Window caption ticker

 Scrolling control hints, display status and native caption sizing.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_CAPTION_TICKER_H
#define CEIMGS_CAPTION_TICKER_H

/* Native host presentation only; no original engine dependencies. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>

#define CEIMGS_APP_TITLE L"CeimGS"

#define CEIMGS_TICKER_CONTROLS \
    L"   MOVEMENT KEYBOARD: CURSOR KEYS / W-A-S-D   ATTACK - CTRL / Z   JUMP - SPACE   " \
    L"P - PAUSE   ESC - QUIT   J/K - SELECT INPUT   " \
    L"MOVEMENT JOYSTICK: STICK / D-PAD   JUMP - BUTTON 2   ATTACK - BUTTON 1   " \
    L"START/PAUSE - BUTTON 3   ESC - BUTTON 4   " \
    L"QUIT MENU: BUTTON 3 - TITLE / CONFIRM EXIT   BUTTON 4 - CANCEL   " \
    L"ALT+ENTER - FULLSCREEN   F1 - HELP   F2 - KEYBOARD   F3 - JOYSTICK   F4 - SOUND (ARROW KEYS)   F5 - CHEATS   F6 - GAMEPLAY   F7 - TICKER   F8 - AUTO-FIRE   F9/F10 - SCALE DOWN/UP   F11 - CAMERA   F12 - PRESENTATION   DEATHDEFIER - INVULNERABILITY   " \
    L"LEAPFROGGER - SKIP LEVEL   "

enum
{
    CEIMGS_TICKER_TIMER_MS = 16,
    /* 70% of the former nominal scrolling velocity. */
    CEIMGS_TICKER_CHAR_US = 107143,
    CEIMGS_TICKER_CHARS = 4u + 36u + 1u + 48u + 1u +
        sizeof(CEIMGS_TICKER_CONTROLS) / sizeof(wchar_t) - 1u,
    CEIMGS_NATIVE_CAPACITY = 2048,
    CEIMGS_NATIVE_DEFAULT_CAPACITY = 512,
    CEIMGS_NATIVE_MAX_PADDING = 64,
    CEIMGS_NATIVE_PREFIX_RESERVE = 160,
    CEIMGS_MIN_GAME_WIDTH = 320,
    CEIMGS_MIN_GAME_HEIGHT = 200
};

/* Fixed field widths keep the crawl period stable when a live label changes. */
static inline int CeimGS_TickerBuildCrawl(
    wchar_t *output, size_t capacity, int joystick, int connected,
    int scale, int width, int height)
{
    wchar_t resolution[49];
    int count;
    const wchar_t *input = !joystick ? L"INPUT: KEYBOARD" :
        connected ? L"INPUT: JOYSTICK" : L"INPUT: JOYSTICK (KEYBOARD FALLBACK)";

    if (!output || capacity <= CEIMGS_TICKER_CHARS)
        return 0;

    if (scale == 1)
        count = swprintf(resolution, 49u, L"MIN SCALE - ORIGINAL RESOLUTION 320x200 (1x)");
    else if (scale >= 2)
        count = swprintf(resolution, 49u, L"%dx SCALE - RESOLUTION %dx%d", scale, width, height);
    else
        count = swprintf(resolution, 49u, L"FIT - RESOLUTION %dx%d", width, height);

    if (count < 0 || count > 48)
        return 0;

    count = swprintf(output, capacity, L"    %-36ls %-48ls " CEIMGS_TICKER_CONTROLS,
        input, resolution);

    return count == CEIMGS_TICKER_CHARS;
}

/* Supply full repeated cycles beyond the measured window width. The extra
 * cycle covers an arbitrary starting phase; reserve room for metrics/status
 * and spacer characters. Windows still owns the actual caption clipping. */
static inline size_t CeimGS_TickerCapacity(unsigned windowPixels, unsigned cyclePixels)
{
    uint64_t cycles, capacity;

    if (windowPixels == 0u || cyclePixels <= CEIMGS_TICKER_CHARS)
        return CEIMGS_NATIVE_DEFAULT_CAPACITY;

    cycles = ((uint64_t)windowPixels + cyclePixels - 1u) / cyclePixels + 1u;
    capacity = cycles * CEIMGS_TICKER_CHARS + CEIMGS_NATIVE_PREFIX_RESERVE + 1u;

    if (capacity > CEIMGS_NATIVE_CAPACITY)
        return CEIMGS_NATIVE_CAPACITY;

    if (capacity < CEIMGS_NATIVE_DEFAULT_CAPACITY)
        return CEIMGS_NATIVE_DEFAULT_CAPACITY;

    return (size_t)capacity;
}

/* Uniform pixel phase from elapsed time, not the number of timer callbacks. */
static inline unsigned CeimGS_TickerPixelPhase(uint64_t elapsedUs, unsigned cyclePixels)
{
    const uint64_t period = (uint64_t)CEIMGS_TICKER_CHARS * CEIMGS_TICKER_CHAR_US;
    return (unsigned)((elapsedUs % period) * cyclePixels / period);
}

static inline unsigned CeimGS_TickerNativePosition(
    uint64_t elapsedUs, const unsigned edges[CEIMGS_TICKER_CHARS + 1u])
{
    unsigned phase = CeimGS_TickerPixelPhase(elapsedUs, edges[CEIMGS_TICKER_CHARS]);
    unsigned lo = 0u, hi = CEIMGS_TICKER_CHARS;

    while (lo + 1u < hi)
    {
        unsigned mid = lo + (hi - lo) / 2u;

        if (edges[mid] <= phase)
            lo = mid;
        else
            hi = mid;
    }

    return lo;
}

/* Native captions cannot clip a partial leading glyph. Approximate its
 * remaining advance with the closest measured narrow-space width. */
typedef struct CeimGSNativeTickerFrame
{
    unsigned position, padding;
} CeimGSNativeTickerFrame;

static inline CeimGSNativeTickerFrame CeimGS_TickerNativeFrame(
    uint64_t elapsedUs, const unsigned edges[CEIMGS_TICKER_CHARS + 1u],
    unsigned spacerPixels)
{
    CeimGSNativeTickerFrame frame;
    unsigned phase = CeimGS_TickerPixelPhase(elapsedUs, edges[CEIMGS_TICKER_CHARS]);

    frame.position = CeimGS_TickerNativePosition(elapsedUs, edges);
    frame.padding = 0u;

    if (spacerPixels != 0u && phase > edges[frame.position])
    {
        unsigned remaining = edges[frame.position + 1u] - phase;
        uint64_t padding = ((uint64_t)remaining + spacerPixels / 2u) / spacerPixels;

        if (padding <= CEIMGS_NATIVE_MAX_PADDING)
        {
            frame.position = (frame.position + 1u) % CEIMGS_TICKER_CHARS;
            frame.padding = (unsigned)padding;
        }
    }

    return frame;
}

static inline int CeimGS_TickerNativePaddedText(
    wchar_t *output, size_t capacity, unsigned fps, unsigned updates,
    unsigned position, unsigned padding, wchar_t spacer, const wchar_t *status,
    const wchar_t *crawl)
{
    int count;

    if (!output || !crawl || capacity == 0u || capacity > CEIMGS_NATIVE_CAPACITY)
        return 0;

    count = swprintf(output, capacity, CEIMGS_APP_TITLE L"  |  FPS %u  |  GAME %u/s  | %ls",
        fps, updates, status != NULL ? status : L"");

    if (count < 0 || (size_t)count >= capacity - 1u)
        return 0;

    position %= CEIMGS_TICKER_CHARS;

    if (padding > CEIMGS_NATIVE_MAX_PADDING || padding >= capacity - 1u - (size_t)count ||
        (padding != 0u && spacer == L'\0'))
        return 0;

    for (unsigned i = 0u; i < padding; ++i)
        output[(size_t)count + i] = spacer;

    for (size_t i = (size_t)count + padding; i < capacity - 1u; ++i)
    {
        output[i] = crawl[position];
        position = (position + 1u) % CEIMGS_TICKER_CHARS;
    }

    output[capacity - 1u] = L'\0';

    return 1;
}

#endif
