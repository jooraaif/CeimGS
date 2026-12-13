/*
 CeimGS - Background restoration stack

 Reconstruct native restoration of screen data saved during drawing.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_restore_stack.h"

#include <string.h>

/* Original sprite drawing uses a threaded undo stack: generated drawing
 * code saves screen words and return tuples, then RESTORE follows that
 * chain to erase the old sprites. This models its stack-pointer ownership,
 * rather than using the host C call stack or clearing the entire screen. */
void Rastan_RestoreStackInit(RastanRestoreStackState *state)
{
    if (state == 0)
        return;

    memset(state, 0, sizeof(*state));
    state->restoreSp = RAST_RESTORE_SENTINEL_SP;
}

uint16_t Rastan_RestoreProducerBegin(
    RastanRestoreStackState *state,
    uint16_t callerCpuSp)
{
    if (state == 0)
        return 0u;

    state->scratchCpuSp = callerCpuSp;
    return state->restoreSp;
}

void Rastan_RestoreProducerEnd(
    RastanRestoreStackState *state,
    uint16_t producerCurrentSp)
{
    if (state == 0)
        return;

    state->restoreSp = producerCurrentSp;
}

uint16_t Rastan_RestoreGeneratedBegin(
    RastanRestoreStackState *state,
    uint16_t callerCpuSp)
{
    return Rastan_RestoreProducerBegin(state, callerCpuSp);
}

void Rastan_RestoreGeneratedEnd(
    RastanRestoreStackState *state,
    uint16_t generatedCurrentSp)
{
    Rastan_RestoreProducerEnd(state, generatedCurrentSp);
}

/* The sentinel is the bottom of the native RTL chain. Reset the producer
 * pointer only after executing the accumulated restoration work. */
RastanRestoreDrainPlan Rastan_RestoreDrain(
    RastanRestoreStackState *state,
    uint16_t callerCpuSp,
    RastanRestoreThreadFn executeThread,
    void *user)
{
    RastanRestoreDrainPlan p;

    memset(&p, 0, sizeof(p));
    p.callerCpuSp = callerCpuSp;
    p.sentinelSp = RAST_RESTORE_SENTINEL_SP;
    p.sentinelRawReturn = RAST_RESTORE_SENTINEL_RAW_RETURN;
    p.sentinelLanding = RAST_RESTORE_SENTINEL_LANDING;
    p.sentinelBank = 0x03u;
    p.resetRestoreSp = RAST_RESTORE_SENTINEL_SP;

    if (state == 0)
        return p;

    state->scratchCpuSp = callerCpuSp;
    p.threadStartSp = state->restoreSp;

    if (executeThread != 0)
    {
        executeThread(
            p.threadStartSp,
            ((uint32_t)p.sentinelBank << 16) | p.sentinelLanding,
            user);
    }

    /* $03:ECE7..$ECEA after the RTL chain reaches the sentinel. */
    state->restoreSp = RAST_RESTORE_SENTINEL_SP;
    return p;
}
