/*
 CeimGS - Wavetable sound effects

 Reconstructed wavetable effect requests and playback service.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_wave_sfx_service.h"

#include <string.h>

static const uint8_t kOscBase[RASTAN_SFX_SLOT_COUNT] =
{
    0x0Eu, 0x11u, 0x14u, 0x17u, 0x1Au, 0x1Du
};

static uint16_t xba16(uint16_t v)
{
    return (uint16_t)((v << 8) | (v >> 8));
}

static void append_doc(RastanWaveSfxPlan *plan, uint8_t reg, uint8_t value)
{
    if (plan->docWriteCount < RASTAN_WAVE_SFX_MAX_DOC_WRITES)
    {
        plan->docWrites[plan->docWriteCount].reg = reg;
        plan->docWrites[plan->docWriteCount].value = value;
        ++plan->docWriteCount;
    }
}

static bool may_replace(const RastanSfxState *state, uint8_t slot,
                        uint16_t rawY, uint16_t newPriority, bool *preempted)
{
    uint16_t oldPriority;
    *preempted = false;
    if ((int16_t)state->slotWord0[slot] < 0)
        return true;
    *preempted = true;
    oldPriority = state->priority[slot];
    if (newPriority > oldPriority)
        return true;
    if (newPriority < oldPriority)
        return false;
    return (rawY & UINT16_C(0x8000)) != 0u;
}

static void build_doc_plan(RastanWaveSfxPlan *plan)
{
    uint8_t o = (uint8_t)plan->oscillatorBase;
    uint8_t v = (uint8_t)(plan->effectiveX & UINT16_C(0x00FF));
    uint8_t p = (uint8_t)(plan->rawA >> 8);
    uint8_t s = (uint8_t)(plan->rawA & UINT16_C(0x00FF));

    if (plan->preempted)
    {
        append_doc(plan, (uint8_t)(0xA0u | o), 0x03u);
        append_doc(plan, (uint8_t)(0xA0u | (uint8_t)(o + 1u)), 0x03u);
        append_doc(plan, (uint8_t)(0xA0u | (uint8_t)(o + 2u)), 0x03u);
    }

    append_doc(plan, (uint8_t)(0x40u | o), v);
    append_doc(plan, (uint8_t)(0x40u | (uint8_t)(o + 1u)), v);
    append_doc(plan, (uint8_t)(0x80u | o), p);
    append_doc(plan, (uint8_t)(0x80u | (uint8_t)(o + 1u)), p);
    append_doc(plan, (uint8_t)(0xC0u | o), s);
    append_doc(plan, (uint8_t)(0xC0u | (uint8_t)(o + 1u)), s);
    append_doc(plan, o, 0xDCu);
    append_doc(plan, (uint8_t)(o + 1u), 0xDCu);
    append_doc(plan, (uint8_t)(0x20u | o), 0x00u);
    append_doc(plan, (uint8_t)(0x20u | (uint8_t)(o + 1u)), 0x00u);
    append_doc(plan, (uint8_t)(0xA0u | o), 0x1Au);
    append_doc(plan, (uint8_t)(0xA0u | (uint8_t)(o + 1u)), 0x02u);
}

RastanWaveSfxResult Rastan_WaveSfxSubmit(
    RastanWaveSfxRawAdapter *adapter,
    uint16_t dcb,
    uint16_t a,
    uint16_t x,
    uint16_t y,
    RastanWaveSfxPlan *planOut)
{
    RastanWaveSfxPlan local;
    RastanWaveSfxResult result;
    uint16_t slotWord;
    uint16_t priority;
    bool preempted;

    memset(&local, 0, sizeof(local));
    local.rawA = a;
    local.rawX = x;
    local.rawY = y;
    local.effectiveX = (adapter != NULL && adapter->gates.raw9D2B == RASTAN_SFX_VOLUME_OVERRIDE_TOKEN)
        ? RASTAN_SFX_VOLUME_OVERRIDE_WORD : x;

    if (adapter == NULL || adapter->sharedState == NULL || adapter->gates.raw2A23 == 0u)
    {
        result = RAST_WAVE_SFX_DISABLED;
        goto done;
    }

    slotWord = (uint16_t)(y & UINT16_C(0x00FF));
    local.slot = (uint8_t)slotWord;
    if (slotWord >= RASTAN_SFX_SLOT_COUNT)
    {
        result = RAST_WAVE_SFX_SLOT_REJECTED;
        goto done;
    }
    priority = (uint16_t)(y & UINT16_C(0x7F00));
    local.maskedPriority = priority;
    local.oscillatorBase = kOscBase[local.slot];

    if (!may_replace(adapter->sharedState, local.slot, y, priority, &preempted))
    {
        local.preempted = preempted;
        result = RAST_WAVE_SFX_PRIORITY_REJECTED;
        goto done;
    }
    local.preempted = preempted;
    local.acceptedX = (uint16_t)((uint16_t)local.slot * 2u);
    local.acceptedY = local.effectiveX;
    build_doc_plan(&local);

    adapter->sharedState->slotWord0[local.slot] = xba16(a);
    adapter->sharedState->slotWord1[local.slot] = a;
    adapter->sharedState->priority[local.slot] = priority;
    result = RAST_WAVE_SFX_ACCEPTED;

done:
    if (planOut != NULL)
        * planOut = local;
    if (adapter != NULL && adapter->sink != NULL)
        adapter->sink(dcb, result, &local, adapter->sinkUser);
    return result;
}

void Rastan_WaveSfxRawDcbCallback(
    uint16_t dcb, uint16_t a, uint16_t x, uint16_t y, void *user)
{
    (void)Rastan_WaveSfxSubmit((RastanWaveSfxRawAdapter *)user, dcb, a, x, y, NULL);
}
