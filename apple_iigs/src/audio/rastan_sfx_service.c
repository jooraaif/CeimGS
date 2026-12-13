/*
 CeimGS - Sampled sound effects

 Reconstruct sampled sound-effect selection and service routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_sfx_service.h"

#include <string.h>

static const uint16_t kDocBase[RASTAN_SFX_SLOT_COUNT] =
{
    UINT16_C(0x7C00), UINT16_C(0xD400), UINT16_C(0xD800),
    UINT16_C(0xDC00), UINT16_C(0xF800), UINT16_C(0xFC00)
};

static const uint8_t kOscBase[RASTAN_SFX_SLOT_COUNT] =
{
    0x0Eu, 0x11u, 0x14u, 0x17u, 0x1Au, 0x1Du
};

static void append_doc(RastanSfxPlan *plan, uint8_t reg, uint8_t value)
{
    if (plan->docWriteCount < RASTAN_SFX_MAX_DOC_WRITES)
    {
        plan->docWrites[plan->docWriteCount].reg = reg;
        plan->docWrites[plan->docWriteCount].value = value;
        ++plan->docWriteCount;
    }
}

static void token_span(uint16_t token, uint16_t doc, RastanSfxCopySpan *span)
{
    span->sourceBank = (uint8_t)(token >> 8);
    span->sourceAddress = (uint16_t)((token & UINT16_C(0x00FF)) << 8);
    span->docDestination = doc;
    span->length = UINT16_C(512);
}

void Rastan_SfxInitShippingState(RastanSfxState *state)
{
    size_t i;
    if (state == NULL)
        return;
    for (i = 0; i < RASTAN_SFX_SLOT_COUNT; ++i)
    {
        state->slotWord0[i] = UINT16_C(0xFFFF);
        state->slotWord1[i] = 0u;
        state->priority[i] = 0u;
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

static void build_doc_plan(RastanSfxPlan *plan)
{
    uint8_t o = (uint8_t)plan->oscillatorBase;
    uint8_t vlo = (uint8_t)(plan->effectiveX & UINT16_C(0x00FF));
    uint8_t vhi = (uint8_t)(plan->effectiveX >> 8);
    uint8_t page = (uint8_t)(plan->docBase >> 8);

    if (plan->preempted)
    {
        append_doc(plan, (uint8_t)(0xA0u | o), 0x03u);
        append_doc(plan, (uint8_t)(0xA0u | (uint8_t)(o + 1u)), 0x03u);
        append_doc(plan, (uint8_t)(0xA0u | (uint8_t)(o + 2u)), 0x03u);
    }

    append_doc(plan, (uint8_t)(0x40u | o), vlo);
    append_doc(plan, (uint8_t)(0x40u | (uint8_t)(o + 1u)), vhi);
    append_doc(plan, (uint8_t)(0x40u | (uint8_t)(o + 2u)), 0x00u);

    append_doc(plan, (uint8_t)(0x80u | o), page);
    append_doc(plan, (uint8_t)(0x80u | (uint8_t)(o + 1u)), page);
    append_doc(plan, (uint8_t)(0x80u | (uint8_t)(o + 2u)), 0x00u);

    append_doc(plan, o, 0xDCu);
    append_doc(plan, (uint8_t)(o + 1u), 0xDCu);
    append_doc(plan, (uint8_t)(o + 2u), 0xB8u);

    append_doc(plan, (uint8_t)(0x20u | o), 0x00u);
    append_doc(plan, (uint8_t)(0x20u | (uint8_t)(o + 1u)), 0x00u);
    append_doc(plan, (uint8_t)(0x20u | (uint8_t)(o + 2u)), 0x01u);

    append_doc(plan, (uint8_t)(0xC0u | o), 0x12u);
    append_doc(plan, (uint8_t)(0xC0u | (uint8_t)(o + 1u)), 0x12u);
    append_doc(plan, (uint8_t)(0xC0u | (uint8_t)(o + 2u)), 0x12u);

    append_doc(plan, (uint8_t)(0xA0u | o), 0x10u);
    append_doc(plan, (uint8_t)(0xA0u | (uint8_t)(o + 1u)), 0x00u);
    append_doc(plan, (uint8_t)(0xA0u | (uint8_t)(o + 2u)), 0x08u);
}

RastanSfxResult Rastan_SfxSubmit(
    RastanSfxRawAdapter *adapter,
    uint16_t dcb,
    uint16_t a,
    uint16_t x,
    uint16_t y,
    RastanSfxPlan *planOut)
{
    RastanSfxPlan local;
    RastanSfxResult result;
    uint8_t slot;
    uint16_t priority;
    bool preempted;

    memset(&local, 0, sizeof(local));
    local.rawA = a;
    local.rawX = x;
    local.rawY = y;
    local.effectiveX = (adapter != NULL && adapter->gates.raw9D2B == RASTAN_SFX_VOLUME_OVERRIDE_TOKEN)
        ? RASTAN_SFX_VOLUME_OVERRIDE_WORD : x;

    if (adapter == NULL || adapter->state == NULL)
    {
        result = RAST_SFX_DISABLED;
        goto done;
    }
    if (adapter->gates.raw2A23 == 0u)
    {
        result = RAST_SFX_DISABLED;
        goto done;
    }
    if ((int16_t)adapter->gates.raw2A1F >= 0 && a >= UINT16_C(0x1000))
    {
        result = RAST_SFX_CATEGORY_REJECTED;
        goto done;
    }

    slot = (uint8_t)(y & UINT16_C(0x0007));
    local.slot = slot;
    if (slot >= RASTAN_SFX_SLOT_COUNT)
    {
        result = RAST_SFX_SLOT_REJECTED;
        goto done;
    }
    priority = (uint16_t)(y & UINT16_C(0x7F00));
    local.maskedPriority = priority;
    local.oscillatorBase = kOscBase[slot];
    local.docBase = kDocBase[slot];

    if (!may_replace(adapter->state, slot, y, priority, &preempted))
    {
        local.preempted = preempted;
        result = RAST_SFX_PRIORITY_REJECTED;
        goto done;
    }
    local.preempted = preempted;
    local.copyCount = RASTAN_SFX_COPY_COUNT;
    token_span(a, local.docBase, &local.copies[0]);
    token_span((uint16_t)(a + 2u), (uint16_t)(local.docBase ^ UINT16_C(0x0200)), &local.copies[1]);
    build_doc_plan(&local);

    adapter->state->slotWord0[slot] = (uint16_t)(a + 4u);
    adapter->state->slotWord1[slot] = local.docBase;
    adapter->state->priority[slot] = priority;
    result = RAST_SFX_ACCEPTED;

done:
    if (planOut != NULL)
        * planOut = local;
    if (adapter != NULL && adapter->sink != NULL)
        adapter->sink(dcb, result, &local, adapter->sinkUser);
    return result;
}

void Rastan_SfxRawDcbCallback(
    uint16_t dcb, uint16_t a, uint16_t x, uint16_t y, void *user)
{
    (void)Rastan_SfxSubmit((RastanSfxRawAdapter *)user, dcb, a, x, y, NULL);
}
