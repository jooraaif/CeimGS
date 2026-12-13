/*
 CeimGS - Fixed-step game clock

 Absolute simulation deadlines and bounded catch-up scheduling.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_GAME_CLOCK_H
#define CEIMGS_GAME_CLOCK_H

#include <stdint.h>

/* The wake-up timer is not the simulation clock. Absolute deadlines retain
 * their phase across ordinary Windows message delivery jitter. */
enum
{
    CEIMGS_GAME_TICK_MS = 50u,
    CEIMGS_GAME_TICK_US = 50000u,
    CEIMGS_GAME_WAKE_MS = 10u,
    CEIMGS_GAME_MAX_CATCHUP = 2u
};

typedef struct CeimGSGameClock
{
    uint64_t nextUs, lastPollUs;
    unsigned rebases;
    int armed;
} CeimGSGameClock;

static inline void CeimGS_GameClockReset(CeimGSGameClock *c)
{
    c->armed = 0;
}

static inline void CeimGS_GameClockArm(CeimGSGameClock *c, uint64_t nowUs)
{
    c->nextUs = nowUs + CEIMGS_GAME_TICK_US;
    c->lastPollUs = nowUs;
    c->armed = 1;
}

/* Never simulate an unbounded backlog after suspension or a long stall.
 * A rebase is observable and invalidates the current wall-clock sample. */
static inline unsigned CeimGS_GameClockDue(CeimGSGameClock *c, uint64_t nowUs)
{
    uint64_t due;

    if (!c->armed)
    {
        CeimGS_GameClockArm(c, nowUs);
        return 0u;
    }

    if (nowUs < c->lastPollUs)
    {
        ++c->rebases;
        CeimGS_GameClockArm(c, nowUs);
        return 0u;
    }

    c->lastPollUs = nowUs;

    if (nowUs < c->nextUs)
        return 0u;

    due = (nowUs - c->nextUs) / CEIMGS_GAME_TICK_US + 1u;

    if (due > CEIMGS_GAME_MAX_CATCHUP)
    {
        ++c->rebases;
        CeimGS_GameClockArm(c, nowUs);
        return 0u;
    }

    c->nextUs += due * CEIMGS_GAME_TICK_US;
    return (unsigned)due;
}

static inline unsigned CeimGS_GameClockFraction(const CeimGSGameClock *c,
    uint64_t nowUs)
{
    uint64_t previous;

    if (!c->armed)
        return 1000u;

    if (nowUs >= c->nextUs)
        return 1000u;

    previous = c->nextUs - CEIMGS_GAME_TICK_US;

    if (nowUs <= previous)
        return 0u;

    return (unsigned)((nowUs - previous) * 1000u / CEIMGS_GAME_TICK_US);
}

#endif
