/*
 CeimGS - Fire Sword projectile snapshot interface

 Types and declarations for fire sword projectile snapshot.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_FIRE_SWORD_SNAPSHOT_H
#define RASTAN_FIRE_SWORD_SNAPSHOT_H

#include <stddef.h>
#include <stdint.h>

#include "dcb/rastan_dcb_runtime.h"

/* Shipping RASTAN1 $02:33BC compact type-$10 projectile snapshot. */
enum
{
    RASTAN_FIRE_SNAPSHOT_ADDR = 0x33BCu,
    RASTAN_FIRE_SNAPSHOT_LAST_INDEX_ADDR = 0x3241u,
    RASTAN_FIRE_SNAPSHOT_X_ADDR = 0x3243u,
    RASTAN_FIRE_SNAPSHOT_Y_ADDR = 0x3257u,
    RASTAN_FIRE_SNAPSHOT_GEOMETRY_ADDR = 0x326Bu,
    RASTAN_FIRE_SNAPSHOT_DCB_ADDR = 0x327Fu,
    RASTAN_FIRE_SNAPSHOT_TYPE = 0x0010u,
    RASTAN_FIRE_SNAPSHOT_CAPACITY = 10u,
    RASTAN_FIRE_SNAPSHOT_EMPTY_LAST_INDEX = 0xFFFEu
};

typedef struct RastanFireSwordSnapshotEntry
{
    RastanDcbIndex dcb;
    int16_t x;
    int16_t y;
    uint16_t geometryMode; /* shipping type-$10 XTRA2 */
} RastanFireSwordSnapshotEntry;

typedef struct RastanFireSwordSnapshotState
{
    RastanFireSwordSnapshotEntry entry[RASTAN_FIRE_SNAPSHOT_CAPACITY];
    size_t entryCount;

    /* Exact shipping $3241: even byte offset of the last compact entry. */
    uint16_t lastListIndex;
} RastanFireSwordSnapshotState;

typedef enum RastanFireSwordSnapshotResult
{
    RASTAN_FIRE_SNAPSHOT_OK = 0,
    RASTAN_FIRE_SNAPSHOT_INVALID_ARGUMENT,
    RASTAN_FIRE_SNAPSHOT_CAPACITY_EXCEEDED
} RastanFireSwordSnapshotResult;

void Rastan_FireSwordSnapshotReset(RastanFireSwordSnapshotState *state);

/*
 * Execute the exact observable $02:33BC scan over the live DCB store.
 *
 * Shipping scans high-water DCB offsets downward, skips inactive/non-$10 slots,
 * and appends matching X/Y/XTRA2/original-DCB values into the four compact
 * 10-word arrays. Therefore entry[0] is the highest matching DCB offset.
 *
 * Retail has no local capacity guard. The portable façade reports an explicit
 * overflow instead of writing beyond the proven ten-entry store.
 */
RastanFireSwordSnapshotResult Rastan_FireSwordSnapshotBuild(
    RastanFireSwordSnapshotState *state);

#endif
