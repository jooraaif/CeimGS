/*
 CeimGS - Original integrity checks

 Preserved reconstruction of native integrity-checking routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_integrity_checker.h"

/*
 * Normalized descriptors decoded from the deliberately scattered tables at
 * $03:E12B/$03:E2C2/$03:E427/$03:E58C/$03:E6F1.
 *
 * The end word is not part of the hashed region; it stores the expected hash.
 * Selector 31 is rejected by the shipping BMI test and is therefore omitted.
 */
const RastanIntegrityRegion
    g_rastanIntegrityRegions[RASTAN_INTEGRITY_REGION_COUNT] = {
    {  0, 0x02, 0x0000, 0x2A18, 0xD0EA },
    {  1, 0x02, 0x8B5E, 0x9D28, 0xE152 },
    {  2, 0x02, 0x3297, 0x45C9, 0x4565 },
    {  3, 0x02, 0x487D, 0x60C1, 0x0DDB },
    {  4, 0x02, 0x614F, 0x821F, 0x0991 },
    {  5, 0x02, 0x9D3D, 0xA391, 0x0056 },
    {  6, 0x02, 0xA3A9, 0xA8ED, 0x8F66 },
    {  7, 0x02, 0xA901, 0xB035, 0xE18D },
    {  8, 0x02, 0xB059, 0xB80B, 0xF588 },
    {  9, 0x02, 0xB82F, 0xBD5F, 0x9D21 },
    { 10, 0x02, 0xBD79, 0xC255, 0x7779 },
    { 11, 0x02, 0xC26F, 0xC5DB, 0x8EAD },
    { 12, 0x02, 0xC5F7, 0xCF8D, 0x0804 },
    { 13, 0x02, 0xCFC0, 0xD192, 0x94F5 },
    { 14, 0x03, 0x0000, 0x0DB8, 0xD229 },
    { 15, 0x03, 0x0F1B, 0x42D3, 0xDE2C },
    { 16, 0x03, 0x42D5, 0x4BF9, 0xBCEB },
    { 17, 0x03, 0x4BFB, 0x5525, 0x070F },
    { 18, 0x03, 0x5527, 0x5E53, 0x03E0 },
    { 19, 0x03, 0x5E55, 0x6785, 0xF1D3 },
    { 20, 0x03, 0x6787, 0x6D19, 0xBA87 },
    { 21, 0x03, 0x6D1F, 0x7289, 0x4C61 },
    { 22, 0x03, 0x728F, 0x7773, 0xBA1C },
    { 23, 0x03, 0x7779, 0x7C85, 0x4CFD },
    { 24, 0x03, 0x7C8B, 0x816F, 0xC7DF },
    { 25, 0x03, 0x8175, 0x8681, 0x0317 },
    { 26, 0x03, 0x9B87, 0xBD75, 0x4564 },
    { 27, 0x03, 0xBD85, 0xC865, 0x2FC6 },
    { 28, 0x03, 0xE892, 0xEC94, 0x83B7 },
    { 29, 0x03, 0xD8B2, 0xE710, 0x9B5D },
    { 30, 0x00, 0x2000, 0x550E, 0xB55B }
};

const RastanIntegrityRegion *Rastan_IntegrityRegionForSelector(uint8_t selector)
{
    if (selector >= RASTAN_INTEGRITY_REGION_COUNT)
        return NULL;
    return &g_rastanIntegrityRegions[selector];
}

uint16_t Rastan_IntegrityHashWord(uint16_t rolling, uint16_t word)
{
    const uint16_t rotated =
        (uint16_t)((uint16_t)(rolling << 1) | (uint16_t)(rolling >> 15));
    return (uint16_t)(rotated + word);
}

uint16_t Rastan_IntegrityHashBuffer(uint16_t rolling,
                                         const uint8_t *bytes,
                                         size_t byteCount)
{
    size_t i;
    if (!bytes || (byteCount & 1u) != 0u)
        return rolling;

    for (i = 0; i < byteCount; i += 2u)
    {
        const uint16_t word =
            (uint16_t)((uint16_t)bytes[i] | ((uint16_t)bytes[i + 1u] << 8));
        rolling = Rastan_IntegrityHashWord(rolling, word);
    }
    return rolling;
}

bool Rastan_IntegrityBeginRegion(RastanIntegrityState *state)
{
    uint16_t previous;
    unsigned attempts;

    if (!state || (state->selectorState & 0x8000u) == 0u)
        return false;

    previous = (uint16_t)(state->selectorState & 0x7FFFu);

    /* Only selectors 0..30 are valid; at most three decrements are needed. */
    for (attempts = 0; attempts < 32u; ++attempts)
    {
        const RastanIntegrityRegion *region;
        uint8_t selector;

        state->rngScratch = (uint16_t)(state->rngScratch - 1u);
        selector = (uint8_t)(state->rngScratch & 0x001Fu);
        if ((uint16_t)selector == previous)
            continue;

        region = Rastan_IntegrityRegionForSelector(selector);
        if (!region)
            continue;

        state->selectorState = selector;
        state->rolling = 0u;
        state->bank = region->bank;
        state->currentAddress = region->startAddress;
        state->endAddress = region->endAddress;
        return true;
    }

    return false;
}

RastanIntegrityStepResult Rastan_IntegrityStep(
    RastanIntegrityState *state,
    RastanIntegrityReadWord readWord,
    void *user)
{
    uint16_t remaining;
    uint16_t bytesThisStep;
    uint16_t words;
    uint16_t i;

    if (!state || !readWord)
        return RASTAN_INTEGRITY_INVALID_STATE;

    if ((state->selectorState & 0x8000u) != 0u)
    {
        if (!Rastan_IntegrityBeginRegion(state))
            return RASTAN_INTEGRITY_INVALID_STATE;
    }

    if (state->currentAddress >= state->endAddress)
        return RASTAN_INTEGRITY_INVALID_STATE;

    remaining = (uint16_t)(state->endAddress - state->currentAddress);
    bytesThisStep = (remaining < RASTAN_INTEGRITY_CHUNK_BYTES)
        ? remaining
        : RASTAN_INTEGRITY_CHUNK_BYTES;

    if ((bytesThisStep & 1u) != 0u || bytesThisStep == 0u)
        return RASTAN_INTEGRITY_INVALID_STATE;

    words = (uint16_t)(bytesThisStep >> 1);
    for (i = 0u; i < words; ++i)
    {
        uint16_t word;
        const uint16_t address =
            (uint16_t)(state->currentAddress + (uint16_t)(i << 1));
        if (!readWord(user, state->bank, address, &word))
            return RASTAN_INTEGRITY_INVALID_STATE;
        state->rolling = Rastan_IntegrityHashWord(state->rolling, word);
    }

    /* Shipping code advances by $40 even when the final chunk is shorter. */
    state->currentAddress =
        (uint16_t)(state->currentAddress + RASTAN_INTEGRITY_CHUNK_BYTES);

    if (state->currentAddress < state->endAddress)
        return RASTAN_INTEGRITY_IN_PROGRESS;

    {
        uint16_t expected;
        const bool ok = readWord(user, state->bank, state->endAddress, &expected);
        state->selectorState |= 0x8000u;
        if (!ok)
            return RASTAN_INTEGRITY_INVALID_STATE;
        return (state->rolling == expected)
            ? RASTAN_INTEGRITY_REGION_PASS
            : RASTAN_INTEGRITY_REGION_FAIL;
    }
}


RastanIntegrityFailureBridgePlan
Rastan_IntegrityFailureBridgePlan(void)
{
    RastanIntegrityFailureBridgePlan plan;

    plan.pushedWord1 = RASTAN_INTEGRITY_FAILURE_PUSH_WORD1;
    plan.pushedStoredPc = RASTAN_INTEGRITY_FAILURE_PUSH_WORD2;
    plan.consumedByPla = RASTAN_INTEGRITY_FAILURE_PEA_WORD;
    plan.rtlBank = (uint8_t)(RASTAN_INTEGRITY_FAILURE_PUSH_WORD1 & 0x00FFu);
    plan.rtlTargetLongAddress =
        ((uint32_t)plan.rtlBank << 16) |
        (uint32_t)(uint16_t)(plan.pushedStoredPc + 1u);
    plan.failureServiceLongAddress = RASTAN_INTEGRITY_FAILURE_SERVICE_ADDR;
    plan.c068FailureValue = RASTAN_INTEGRITY_FAILURE_C068_VALUE;
    return plan;
}
