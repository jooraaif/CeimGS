/*
 CeimGS - DOC interrupt handlers

 Reconstruct the original oscillator interrupt handling routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_doc_irq_handlers.h"

#include <string.h>

/* Oscillators 0..13 form seven music pairs. The remaining 18 are
 * arranged as six three-oscillator SFX slots; completion handlers must
 * distinguish the base member from the tail of each slot. */
static const uint8_t kSfxBase[RAST_DOC_SFX_SLOT_COUNT] =
{
    0x0E, 0x11, 0x14, 0x17, 0x1A, 0x1D
};

static void clear_plan(Rastan_DocWritePlan *plan)
{
    if (plan != NULL)
    {
        memset(plan, 0, sizeof(*plan));
    }
}

static bool add_write(Rastan_DocWritePlan *plan, uint8_t reg, uint8_t value)
{
    if (plan == NULL || plan->writeCount >= RAST_DOC_IRQ_MAX_WRITES)
    {
        return false;
    }
    plan->writes[plan->writeCount].reg = reg;
    plan->writes[plan->writeCount].value = value;
    ++plan->writeCount;
    return true;
}

bool Rastan_DocIrqIsPhasePairOscillator(uint8_t oscillator)
{
    return oscillator <= 12u && (oscillator & 1u) == 0u;
}

bool Rastan_DocIrqIsSfxBaseOscillator(uint8_t oscillator, unsigned *slotOut)
{
    unsigned i;
    for (i = 0; i < RAST_DOC_SFX_SLOT_COUNT; ++i)
    {
        if (kSfxBase[i] == oscillator)
        {
            if (slotOut != NULL)
            {
                *slotOut = i;
            }
            return true;
        }
    }
    return false;
}

bool Rastan_DocIrqIsSfxTailOscillator(uint8_t oscillator, unsigned *slotOut)
{
    unsigned i;
    for (i = 0; i < RAST_DOC_SFX_SLOT_COUNT; ++i)
    {
        if ((uint8_t)(kSfxBase[i] + 2u) == oscillator)
        {
            if (slotOut != NULL)
            {
                *slotOut = i;
            }
            return true;
        }
    }
    return false;
}

bool Rastan_DocIrqPlanPhasePairCompletion(uint8_t oscillator,
                                               uint8_t secondControlRead,
                                               Rastan_DocWritePlan *plan)
{
    clear_plan(plan);
    if (!Rastan_DocIrqIsPhasePairOscillator(oscillator) || plan == NULL)
    {
        return false;
    }

    /* $09D0..$09E8 wrappers feed $09EA with A=$80+oscillator. */
    return add_write(plan, (uint8_t)(0x80u | oscillator), 0x40u) &&
           add_write(plan, (uint8_t)(0xC0u | oscillator), 0x12u) &&
           add_write(plan, (uint8_t)(0xA0u | oscillator),
                     (uint8_t)(secondControlRead & 0x17u));
}

bool Rastan_DocIrqPlanSfxBaseCompletion(uint8_t oscillator,
                                             Rastan_SfxIrqState *state,
                                             Rastan_DocWritePlan *plan)
{
    unsigned slot;
    clear_plan(plan);
    if (state == NULL || plan == NULL ||
        !Rastan_DocIrqIsSfxBaseOscillator(oscillator, &slot))
    {
        return false;
    }

    if (!add_write(plan, (uint8_t)(0xA0u | oscillator), 0x03u) ||
        !add_write(plan, (uint8_t)((0xA0u | oscillator) + 1u), 0x03u))
    {
        return false;
    }

    /* $99 $C3,$0D writes only the high byte: signed slotWord0 becomes negative. */
    state->slotWord0[slot] = (uint16_t)(state->slotWord0[slot] | 0xFF00u);
    return true;
}

bool Rastan_DocIrqHandleSfxTail(uint8_t oscillator,
                                     uint8_t secondBaseControlRead,
                                     Rastan_SfxIrqState *state,
                                     Rastan_SfxCopyChunk0302 copyChunk0302,
                                     void *copyUser,
                                     Rastan_DocWritePlan *plan,
                                     bool *slotFreedOut)
{
    unsigned slot;
    uint8_t base;

    clear_plan(plan);
    if (slotFreedOut != NULL)
    {
        *slotFreedOut = false;
    }
    if (state == NULL || plan == NULL || copyChunk0302 == NULL ||
        !Rastan_DocIrqIsSfxTailOscillator(oscillator, &slot))
    {
        return false;
    }

    /* Exact first action of $086E/$089F/...: JSR $0302 with X=slot*2. */
    copyChunk0302(slot, copyUser);

    /* Copy the next chunk before deciding whether the base has stopped.
     * A tail interrupt is not by itself permission to release the slot. */
    base = kSfxBase[slot];
    if ((secondBaseControlRead & 0x01u) == 0u)
    {
        return true;
    }

    if (!add_write(plan, (uint8_t)(0xA0u | base), 0x03u) ||
        !add_write(plan, (uint8_t)((0xA0u | base) + 1u), 0x03u) ||
        !add_write(plan, (uint8_t)((0xA0u | base) + 2u), 0x03u))
    {
        return false;
    }
    state->slotWord0[slot] = (uint16_t)(state->slotWord0[slot] | 0xFF00u);
    if (slotFreedOut != NULL)
    {
        *slotFreedOut = true;
    }
    return true;
}
