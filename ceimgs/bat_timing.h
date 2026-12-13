/*
 CeimGS - Bat wave timing diagnostics

 Read-only timing samples and wave interval tracking across interruptions.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_BAT_TIMING_H
#define CEIMGS_BAT_TIMING_H

#include <stddef.h>
#include <stdint.h>
#include <wchar.h>
#include "game_clock.h"

/* Match the explicit one-character opt-in used by other Win32 traces. */
static inline int CeimGS_BatTimingRequested(size_t length, wchar_t first)
{
    return length == 1u && first == L'1';
}

/* Read-only host diagnostic. LAST is measured wall time; interrupted NOW
 * falls back to the original counter in fixed-step simulation seconds. */
typedef struct CeimGSBatTiming
{
    uint64_t originMs, elapsedMs, lastMs;
    unsigned phase, respawns, totalWaves, counter, waveNumber;
    int initialized, continuous, lastValid;
} CeimGSBatTiming;

static inline void CeimGS_BatTimingInterrupt(CeimGSBatTiming *t)
{
    t->continuous = 0;
    t->elapsedMs = 0u;
}

static inline void CeimGS_BatTimingSample(CeimGSBatTiming *t, uint64_t now,
    unsigned phase, unsigned respawns, unsigned totalWaves, unsigned counter)
{
    if (!t->initialized || t->phase != phase || t->respawns != respawns ||
        totalWaves < t->totalWaves)
    {
        t->initialized = 1;
        t->phase = phase;
        t->respawns = respawns;
        t->waveNumber = 0u;
        t->lastValid = 0;
        t->lastMs = 0u;
        t->continuous = (counter == 0u);
        t->originMs = now;
    }
    else if (totalWaves != t->totalWaves)
    {
        t->lastValid = t->continuous && now >= t->originMs &&
            totalWaves - t->totalWaves == 1u;
        t->lastMs = t->lastValid ? now - t->originMs : 0u;
        t->waveNumber += totalWaves - t->totalWaves;
        t->originMs = now;
        t->continuous = 1;
    }
    else if (counter < t->counter)
    {
        /* Original sufficient-progress reset: restart timing, not wave tier. */
        t->originMs = now;
        t->continuous = 1;
    }

    t->totalWaves = totalWaves;
    t->counter = counter;
    t->elapsedMs = t->continuous && now >= t->originMs ? now - t->originMs : 0u;
}

static inline int CeimGS_BatTimingFormat(const CeimGSBatTiming *t,
    wchar_t *out, size_t capacity)
{
    wchar_t last[32], elapsed[32];
    const uint64_t displayMs = t->continuous ? t->elapsedMs :
        (uint64_t)t->counter * CEIMGS_GAME_TICK_MS;

    if (t->lastValid)
        (void)swprintf(last, 32u, L"%llu.%02llus",
            (unsigned long long)(t->lastMs / 1000u),
            (unsigned long long)(t->lastMs % 1000u / 10u));
    else
        (void)swprintf(last, 32u, L"--");

    /* A menu interrupts wall-clock calibration, not the original DP B4
     * counter. Keep a useful running display without inventing a measurement. */
    (void)swprintf(elapsed, 32u, L"%llu.%02llus",
        (unsigned long long)(displayMs / 1000u),
        (unsigned long long)(displayMs % 1000u / 10u));

    return swprintf(out, capacity, L"BAT %u | LAST %ls | %ls %ls",
        t->waveNumber, last, t->continuous ? L"NOW" : L"SIM", elapsed);
}

#endif
