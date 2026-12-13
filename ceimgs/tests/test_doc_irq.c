/*
 CeimGS - DOC interrupt regression tests

 Verify oscillator interrupt presentation and acknowledgment.
 See LEGAL.md for copyright and licensing information.
*/

#include "doc_irq.h"
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    CeimGSDocIrq irq = {0};
    unsigned v;
    for (v = 0; v < 32; ++v) {
        CeimGS_DocIrqRaise(&irq, v);
        CHECK(CeimGS_DocIrqEndSlot(&irq, v) == -1);
        CHECK(irq.active && irq.presented == v);
        CHECK(CeimGS_DocIrqEndSlot(&irq, v + 1u) == (int)v);
        CHECK(!irq.active && irq.pending == 0u);
    }
    /* Adjacent requests cannot replace a presented request. */
    CeimGS_DocIrqRaise(&irq, 14);
    CHECK(CeimGS_DocIrqEndSlot(&irq, 14) == -1);
    CeimGS_DocIrqRaise(&irq, 15);
    CHECK(CeimGS_DocIrqEndSlot(&irq, 15) == 14);
    CHECK(irq.pending == (UINT32_C(1) << 15));
    for (v = 16; v < 34; ++v) CHECK(CeimGS_DocIrqEndSlot(&irq, v) == -1);
    for (v = 0; v < 15; ++v) CHECK(CeimGS_DocIrqEndSlot(&irq, v) == -1);
    CHECK(CeimGS_DocIrqEndSlot(&irq, 15) == -1);
    CHECK(CeimGS_DocIrqEndSlot(&irq, 16) == 15);
    /* Control writes cancel waiting requests; presented latch survives. */
    CeimGS_DocIrqRaise(&irq, 2);
    CeimGS_DocIrqControlWrite(&irq, 2);
    CHECK(CeimGS_DocIrqEndSlot(&irq, 2) == -1 && !irq.active);
    CeimGS_DocIrqRaise(&irq, 31);
    CHECK(CeimGS_DocIrqEndSlot(&irq, 31) == -1);
    CeimGS_DocIrqControlWrite(&irq, 31);
    CHECK(irq.active && irq.pending == 0u);
    CHECK(CeimGS_DocIrqEndSlot(&irq, 32) == 31);
    CHECK(CeimGS_DocIrqEndSlot(&irq, 33) == -1);
    puts("DOC IRQ candidate: 32 voices, pending, cancellation, refresh slot passed");
    return 0;
}
