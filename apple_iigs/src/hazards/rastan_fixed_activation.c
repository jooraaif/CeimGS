/*
 CeimGS - Fixed hazard activation

 Reconstruct native fixed-object activation and dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_fixed_activation.h"
#include "rastan_fixed_activation_records.h"

/*
 * Shipping section-local record ranges
 * ====================================
 *
 * Resident $02:487D uses two relocated tables from the decoded RASTAN2 data
 * image:
 *
 *   $03:E14C -> exclusive lower record byte-offset
 *   $03:E164 -> inclusive upper record byte-offset
 *
 * A value of $FFFF in the upper table means the section has no records.
 *
 * The values below come from the successfully decoded/relocated shipping
 * RASTAN2 image, not from treating file offsets as absolute runtime addresses.
 */
const RastanFixedActivationRange
g_rastanFixedActivationRanges[12] = {
    /*             lower  upper  count */
    /* R1A */ { 0xFFFE, 0x0020, 17 },
    /* R1B */ { 0x0020, 0x0044, 18 },
    /* R1C */ { 0xFFFF, 0xFFFF,  0 },

    /* R2A */ { 0x0044, 0x0072, 23 },
    /* R2B */ { 0x0072, 0x0090, 15 },
    /* R2C */ { 0xFFFF, 0xFFFF,  0 },

    /* R3A */ { 0x0090, 0x00C8, 28 },
    /* R3B */ { 0x00C8, 0x00EA, 17 },
    /* R3C */ { 0xFFFF, 0xFFFF,  0 },

    /* R4A */ { 0x00EA, 0x0132, 36 },
    /* R4B */ { 0x0132, 0x0144,  9 },
    /* R4C */ { 0xFFFF, 0xFFFF,  0 }
};

int Rastan_FixedActivationWindowMatches(
    uint16_t playerX,
    uint16_t playerY,
    uint16_t recordX,
    uint16_t recordY)
{
    if (playerY != recordY)
        return 0;

    return playerX >= recordX &&
           playerX < (uint16_t)(recordX + 32u);
}

bool Rastan_FixedActivationTerrainGate(
    bool groundCarry,
    uint16_t groundResult)
{
    return groundCarry && (groundResult & RAST_FIXED_ACTIVATION_TERRAIN_GATE) != 0u;
}

bool Rastan_FixedActivationScan(
    uint16_t section,
    uint16_t playerX,
    uint16_t playerY,
    const uint16_t *stateWords,
    size_t stateWordCount,
    RastanFixedActivationMatch *matchOut)
{
    uint16_t start;
    uint16_t end;
    uint16_t i;

    if (section >= 12u || stateWords == NULL ||
        stateWordCount < RAST_FIXED_ACTIVATION_RECORDS) {
        return false;
    }

    start = g_rastanSectionRecordStart[section];
    end = g_rastanSectionRecordStart[section + 1u];

    /* Retail $487D returns immediately for the four empty C/boss sections. */
    if (start == end)
        return false;

    /*
     * $487D starts from upperInclusive and decrements X by two. Normalized
     * record indexes therefore scan end-1, end-2, ... start.
     */
    i = end;
    while (i > start)
    {
        const RastanFixedActivationRecordDef *record;
        uint16_t index = (uint16_t)(i - 1u);

        --i;
        record = &g_rastanFixedActivationRecords[index];

        if ((int16_t)stateWords[index] < 0)
            continue;

        if (!Rastan_FixedActivationWindowMatches(
                playerX, playerY, record->triggerX, record->triggerY)) {
            continue;
        }

        if (matchOut != NULL)
        {
            matchOut->recordIndex = index;
            matchOut->recordOffset = record->recordOffset;
            matchOut->callback = record->callback;
        }
        return true;
    }

    return false;
}

RastanFixedActivationDispatchResult
Rastan_FixedActivationScanAndExecute(
    uint16_t section,
    uint16_t playerX,
    uint16_t playerY,
    const RastanFixedCallbackServices *services)
{
    RastanFixedActivationDispatchResult out;
    uint16_t start;
    uint16_t end;
    uint16_t i;

    out.matched = false;
    out.match.recordIndex = 0u;
    out.match.recordOffset = 0u;
    out.match.callback = 0u;
    out.execution.status = RAST_FIXED_CALLBACK_EXEC_MISSING_SERVICE;
    out.execution.callbackAddress = 0u;
    out.execution.finalA = 0u;
    out.execution.finalX = 0u;
    out.execution.finalY = 0u;
    out.execution.executedInstructions = 0u;

    if (section >= 12u || services == NULL || services->read16 == NULL)
        return out;

    start = g_rastanSectionRecordStart[section];
    end = g_rastanSectionRecordStart[section + 1u];
    i = end;
    while (i > start)
    {
        const RastanFixedActivationRecordDef *record;
        uint16_t index = (uint16_t)(i - 1u);
        uint16_t state;

        --i;
        record = &g_rastanFixedActivationRecords[index];
        state = services->read16(
            0x0245F1u + (uint32_t)record->recordOffset,
            services->memoryUser);
        if ((int16_t)state < 0)
            continue;
        if (!Rastan_FixedActivationWindowMatches(
                playerX, playerY, record->triggerX, record->triggerY))
            continue;

        out.matched = true;
        out.match.recordIndex = index;
        out.match.recordOffset = record->recordOffset;
        out.match.callback = record->callback;
        out.execution = Rastan_FixedCallbackExecute(record->callback, services);
        return out;
    }
    return out;
}

/*
 * Resident interpreter $02:487D
 * =============================
 *
 * Input:
 *   current section index = $2A2D
 *
 * Range selection:
 *
 *   section = $2A2D
 *   lowerExclusive = table[$E14C + section*2]
 *   upperInclusive = table[$E164 + section*2]
 *
 * If upperInclusive is negative/$FFFF, return without activation.
 *
 * The interpreter scans record offsets downward by two inside the selected
 * section-local range.
 *
 * For each record:
 *
 *   triggerY = [$03:E2E1 + recordOffset]
 *   if triggerY != playerY:
 *       continue
 *
 *   persistentState = [$02:45F1 + recordOffset]
 *   if persistentState is negative:
 *       continue
 *
 *   triggerX = [$03:E17C + recordOffset]
 *   if playerX < triggerX:
 *       continue
 *   if playerX >= triggerX + 32:
 *       continue
 *
 * On a match:
 *
 *   callback = [$03:E5AB + recordOffset]
 *
 * The routine decrements callback, pushes it, and executes RTS.  On 65816 this
 * is a dynamic-call idiom: RTS consumes callback-1 and transfers execution to
 * callback.
 *
 * Therefore each fixed-activation record contains at least:
 *
 *   - section-local record offset
 *   - exact activation X
 *   - exact activation Y
 *   - persistent per-placement state word
 *   - callback/constructor address
 *
 * C/BOSS SECTION RESULT
 * ---------------------
 *
 * R1C/R2C/R3C/R4C each contain zero records.
 *
 * This independently proves that the four C sections do not use the ordinary
 * fixed-activation stream. Their runtime is installed through the separate
 * section-special / boss-overlay orchestration already reconstructed at
 * $41FD/$4205.
 *
 * A/B sections contain all 163 records:
 *
 *   R1A 17
 *   R1B 18
 *   R2A 23
 *   R2B 15
 *   R3A 28
 *   R3B 17
 *   R4A 36
 *   R4B  9
 */


bool Rastan_FixedActivationPreparePhase(
    uint16_t phase,
    uint16_t *stateWords,
    size_t stateWordCount)
{
    uint16_t start;
    uint16_t end;
    uint16_t i;

    if (phase >= 12u || stateWords == NULL ||
        stateWordCount < RAST_FIXED_ACTIVATION_RECORDS) {
        return false;
    }

    start = g_rastanSectionRecordStart[phase];
    end = g_rastanSectionRecordStart[phase + 1u];

    /* Final C/boss phases have $FFFF upper entries and execute no copy loop. */
    if (start == end)
    {
        return false;
    }

    /* Final $26E6 copies upperInclusive down by two to lowerExclusive. */
    i = end;
    while (i > start)
    {
        --i;
        stateWords[i] = g_rastanFixedActivationInitialState[i];
    }

    /* Loop exits through CPX equality in retail, so C=1. */
    return true;
}
