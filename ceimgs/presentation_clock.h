/*
 CeimGS - Independent presentation clock

 Rational display deadlines without changing simulation or audio timing.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_PRESENTATION_CLOCK_H
#define CEIMGS_PRESENTATION_CLOCK_H
#include <stdint.h>

/* Host-only 60 Hz presentation grid. No simulation/input/audio ownership.
 * Absolute rational deadlines avoid 16 ms rounding drift; late wakes
 * select the next future deadline and never accumulate render debt. */
typedef struct CeimGSPresentationClock
{
    uint64_t epochUs, lastUs, nextUs;
} CeimGSPresentationClock;

static inline void CeimGS_PresentationClockArm(CeimGSPresentationClock *c, uint64_t nowUs)
{
    c->epochUs = nowUs;
    c->lastUs = nowUs;
    c->nextUs = nowUs + 16667u;
}

static inline int CeimGS_PresentationClockDue(CeimGSPresentationClock *c, uint64_t nowUs)
{
    uint64_t elapsed, frame;

    if (nowUs < c->lastUs)
    {
        CeimGS_PresentationClockArm(c, nowUs);
        return 0;
    }

    c->lastUs = nowUs;

    if (nowUs < c->nextUs)
        return 0;

    elapsed = nowUs - c->epochUs;

    /* Split whole seconds to avoid multiplying an unbounded elapsed time. */
    frame = (elapsed % UINT64_C(1000000)) * 60u / 1000000u + 1u;
    c->nextUs = c->epochUs + (elapsed / 1000000u) * 1000000u +
        (frame * 1000000u + 59u) / 60u;

    return 1;
}

#endif
