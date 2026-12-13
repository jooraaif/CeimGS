/*
 CeimGS - Fire Sword projectile snapshot

 Capture projectile state for native collision processing.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_fire_sword_snapshot.h"

#include <string.h>

void Rastan_FireSwordSnapshotReset(RastanFireSwordSnapshotState *state)
{
    if (state == NULL)
        return;

    memset(state, 0, sizeof(*state));
    state->lastListIndex = RASTAN_FIRE_SNAPSHOT_EMPTY_LAST_INDEX;
}

/* Freeze projectile geometry before DODCBS, not before each collision.
 * The list is deliberately built from high slots to low slots; the shared
 * collision consumer traverses it backwards. Captured DCB offsets remain
 * native slot references even if the live slot is reused during dispatch. */
RastanFireSwordSnapshotResult Rastan_FireSwordSnapshotBuild(
    RastanFireSwordSnapshotState *state)
{
    uint16_t slot;

    if (state == NULL)
        return RASTAN_FIRE_SNAPSHOT_INVALID_ARGUMENT;

    Rastan_FireSwordSnapshotReset(state);
    slot = Rastan_DcbHighWaterCount();

    while (slot != 0u)
    {
        RastanDcbIndex dcb;
        RastanDcbView v;
        RastanFireSwordSnapshotEntry *out;

        --slot;
        dcb = (RastanDcbIndex)(slot << 1);
        v = Rastan_DcbRead(dcb);

        if ((int16_t)v.type < 0 || v.type != RASTAN_FIRE_SNAPSHOT_TYPE)
            continue;

        if (state->entryCount >= RASTAN_FIRE_SNAPSHOT_CAPACITY)
            return RASTAN_FIRE_SNAPSHOT_CAPACITY_EXCEEDED;

        out = &state->entry[state->entryCount];
        out->dcb = dcb;
        out->x = v.x;
        out->y = v.y;
        out->geometryMode = v.xtra2;
        ++state->entryCount;
    }

    if (state->entryCount != 0u)
        state->lastListIndex = (uint16_t)((state->entryCount - 1u) << 1);

    return RASTAN_FIRE_SNAPSHOT_OK;
}
