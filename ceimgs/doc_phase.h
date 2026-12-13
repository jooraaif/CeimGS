/*
 CeimGS - DOC phase interface

 Oscillator visit result and phase stepping interface.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_DOC_PHASE_H
#define CEIMGS_DOC_PHASE_H

#include <stdint.h>
#include <stdbool.h>

typedef struct CeimGSDocPhaseStep
{
    uint8_t sample;
    bool wrapped;
} CeimGSDocPhaseStep;

/* One active oscillator visit in the fixed 32-oscillator IIgs candidate.
 * IRQ dispatch, oscillator modes and host PCM mixing remain caller-owned. */
CeimGSDocPhaseStep CeimGS_DocPhaseTick(uint8_t pointer, uint8_t config,
    uint16_t frequency, uint32_t *phase, const uint8_t ram[65536]);

#endif
