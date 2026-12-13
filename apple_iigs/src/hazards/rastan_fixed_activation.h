/*
 CeimGS - Fixed hazard activation interface

 Types and declarations for fixed hazard activation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_FIXED_ACTIVATION_H
#define RASTAN_FIXED_ACTIVATION_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include "rastan_stage_orchestration.h"
#include "rastan_fixed_callback_executor.h"

typedef struct RastanFixedActivationRange
{
    uint16_t lowerExclusiveOffset;
    uint16_t upperInclusiveOffset;
    uint16_t recordCount;
} RastanFixedActivationRange;

/* Authored placement trigger, distinct from the random encounter system.
 * The record offset identifies persistent stage state as well as a callback
 * in the original activation data; coordinates alone are not its identity. */
typedef struct RastanFixedActivationRecord
{
    uint16_t recordOffset;
    uint16_t triggerX;
    uint16_t triggerY;
    uint16_t callback;
} RastanFixedActivationRecord;

extern const RastanFixedActivationRange
    g_rastanFixedActivationRanges[12];

/*
 * Exact total number of authored records scanned by resident $02:487D.
 */
enum
{
    RAST_FIXED_ACTIVATION_RECORD_COUNT = 163,
    RAST_FIXED_ACTIVATION_TERRAIN_GATE = 0x0080
};

/*
 * Returns nonzero when Rastan is inside the shipping activation window:
 *
 *     playerY == recordY
 *     recordX <= playerX < recordX + 32
 *
 * Persistent record-state eligibility is checked separately by the runtime.
 */
int Rastan_FixedActivationWindowMatches(
    uint16_t playerX,
    uint16_t playerY,
    uint16_t recordX,
    uint16_t recordY);

typedef struct RastanFixedActivationMatch
{
    uint16_t recordIndex;
    uint16_t recordOffset;
    uint16_t callback;
} RastanFixedActivationMatch;

/* Final player-ground gate at $02:8CCB: Carry set + terrain bit $0080. */
bool Rastan_FixedActivationTerrainGate(
    bool groundCarry,
    uint16_t groundResult);

/*
 * Executable model of resident $02:487D. Scans the selected section's
 * authored records in shipping descending record-offset order and returns
 * the first eligible callback. stateWords models $02:45F1+recordOffset.
 */
bool Rastan_FixedActivationScan(
    uint16_t section,
    uint16_t playerX,
    uint16_t playerY,
    const uint16_t *stateWords,
    size_t stateWordCount,
    RastanFixedActivationMatch *matchOut);

typedef struct RastanFixedActivationDispatchResult
{
    bool matched;
    RastanFixedActivationMatch match;
    RastanFixedCallbackExecResult execution;
} RastanFixedActivationDispatchResult;

/*
 * Portable end-to-end fixed-placement path. This is the Pass128 descending
 * scan over the resident persistent-state words followed immediately by the
 * Pass150 callback executor. The same byte-addressable memory service is used
 * for eligibility and callback side effects, so odd-address resident words
 * such as $45F1+recordOffset remain exact.
 */
RastanFixedActivationDispatchResult
Rastan_FixedActivationScanAndExecute(
    uint16_t section,
    uint16_t playerX,
    uint16_t playerY,
    const RastanFixedCallbackServices *services);

/*
 * Final resident $02:26E6 phase initializer.
 *
 * stateWords[recordOffset/2] models resident $02:45F1+recordOffset. Only the
 * selected phase slice is rewritten; all other persistent placement states are
 * preserved. The copy is performed in the same descending record order as
 * retail.
 *
 * Return value is the exact carry reaching the caller's RTS for valid phases:
 * true when a nonempty A/B slice ran through the final CPX equality (C=1),
 * false for the four empty $FFFF C/boss slices (C=0). Invalid arguments also
 * return false and do not mutate stateWords.
 */
bool Rastan_FixedActivationPreparePhase(
    uint16_t phase,
    uint16_t *stateWords,
    size_t stateWordCount);

#endif
