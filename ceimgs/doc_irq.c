/*
 CeimGS - DOC interrupt handling

 Oscillator interrupt requests, presentation and acknowledgment.
 See LEGAL.md for copyright and licensing information.
*/

#include "doc_irq.h"

void CeimGS_DocIrqRaise(CeimGSDocIrq *irq, unsigned voice)
{
    if (voice < 32u)
        irq->pending |= UINT32_C(1) << voice;
}

void CeimGS_DocIrqControlWrite(CeimGSDocIrq *irq, unsigned voice)
{
    /* A control write cancels a waiting request, not the presented latch. */
    if (voice < 32u)
        irq->pending &= ~(UINT32_C(1) << voice);
}

int CeimGS_DocIrqEndSlot(CeimGSDocIrq *irq, unsigned slot)
{
    /* The host candidate acknowledges at the end of the following slot.
     * A request from this slot is only presented, never acknowledged here. */
    if (irq->active)
    {
        unsigned voice = irq->presented;
        irq->pending &= ~(UINT32_C(1) << voice);
        irq->active = false;
        return (int)voice;
    }

    if (slot < 32u && (irq->pending & (UINT32_C(1) << slot)))
    {
        irq->presented = slot;
        irq->active = true;
    }

    return -1;
}
