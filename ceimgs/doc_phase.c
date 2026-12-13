/*
 CeimGS - DOC oscillator phase

 Wave RAM addressing, sample selection and phase advancement.
 See LEGAL.md for copyright and licensing information.
*/

#include "doc_phase.h"

CeimGSDocPhaseStep CeimGS_DocPhaseTick(uint8_t pointer, uint8_t config,
    uint16_t frequency, uint32_t *phase, const uint8_t ram[65536])
{
    /* DOC table size and resolution are separate controls. Table size
     * aligns the wave-RAM base; resolution selects the phase counter's
     * wrap period. Frequency advances the integer phase, not a byte index. */
    const unsigned size = (config >> 3u) & 7u;
    const unsigned resolution = config & 7u;
    const uint32_t tableMask = (UINT32_C(256) << size) - 1u;
    const uint32_t period = UINT32_C(1) << (17u + resolution);
    const unsigned shift = 9u + resolution - size;
    const uint32_t current = *phase & (period - 1u);
    const uint32_t base = ((uint32_t)pointer << 8u) & ~tableMask;
    const uint32_t next = current + frequency;
    CeimGSDocPhaseStep step;

    /* Output the current sample before advancing phase. The wrap flag is
     * consumed by the oscillator/mode/IRQ owner outside this helper. */
    step.sample = ram[base + ((current >> shift) & tableMask)];
    step.wrapped = next >= period;
    *phase = next & (period - 1u);

    return step;
}
