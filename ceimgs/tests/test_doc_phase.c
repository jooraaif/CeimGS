/*
 CeimGS - DOC phase regression tests

 Verify oscillator addressing, phase advancement and wrap behavior.
 See LEGAL.md for copyright and licensing information.
*/

#include "doc_phase.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    static uint8_t ram[65536];
    unsigned s, r;
    for (s = 0; s < 8; ++s) for (r = 0; r < 8; ++r) {
        const uint8_t cfg = (uint8_t)((s << 3u) | r);
        const uint32_t length = UINT32_C(256) << s;
        const uint32_t period = UINT32_C(1) << (17u + r);
        const uint32_t width = period / length;
        const uint32_t base = UINT32_C(0xFF00) & ~(length - 1u);
        uint32_t phase;
        CeimGSDocPhaseStep step;
        memset(ram, 128, sizeof(ram));
        ram[base] = 201; ram[base + length - 1u] = 79;
        phase = 0;
        step = CeimGS_DocPhaseTick(255, cfg, 0, &phase, ram);
        CHECK(step.sample == 201 && !step.wrapped && phase == 0);
        phase = period - width;
        step = CeimGS_DocPhaseTick(255, cfg, 1, &phase, ram);
        CHECK(step.sample == 79 && !step.wrapped && phase == period - width + 1u);
        phase = period - 1u;
        step = CeimGS_DocPhaseTick(255, cfg, 3, &phase, ram);
        CHECK(step.sample == 79 && step.wrapped && phase == 2);
        if (width < UINT16_MAX) {
            phase = period - width - 1u;
            step = CeimGS_DocPhaseTick(255, cfg, UINT16_MAX, &phase, ram);
            CHECK(step.sample == 128 && step.wrapped && phase == UINT16_MAX - width - 1u);
        }
        ram[base] = 0; phase = 0;
        step = CeimGS_DocPhaseTick(255, cfg, 1, &phase, ram);
        CHECK(step.sample == 0 && !step.wrapped && phase == 1);
    }
    puts("DOC phase: all 64 configurations passed");
    return 0;
}
