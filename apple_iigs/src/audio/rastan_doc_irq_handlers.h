/*
 CeimGS - DOC interrupt handlers interface

 Declarations and interfaces for the reconstructed routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DOC_IRQ_HANDLERS_H
#define RASTAN_DOC_IRQ_HANDLERS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

enum
{
    RAST_DOC_PHASE_PAIR_COUNT = 7,
    RAST_DOC_SFX_SLOT_COUNT = 6,
    RAST_DOC_IRQ_MAX_WRITES = 6
};

    typedef struct Rastan_DocWrite
    {
        uint8_t reg;
        uint8_t value;
    } Rastan_DocWrite;

    typedef struct Rastan_DocWritePlan
    {
        Rastan_DocWrite writes[RAST_DOC_IRQ_MAX_WRITES];
        size_t writeCount;
    } Rastan_DocWritePlan;

    typedef struct Rastan_SfxIrqState
    {
        uint16_t slotWord0[RAST_DOC_SFX_SLOT_COUNT];
    } Rastan_SfxIrqState;

    typedef void (*Rastan_SfxCopyChunk0302)(unsigned slot, void *user);

    bool Rastan_DocIrqIsPhasePairOscillator(uint8_t oscillator);
    bool Rastan_DocIrqIsSfxBaseOscillator(uint8_t oscillator, unsigned *slotOut);
    bool Rastan_DocIrqIsSfxTailOscillator(uint8_t oscillator, unsigned *slotOut);

/* Retail handlers selected by Pass-87's $03:084B table. */
    bool Rastan_DocIrqPlanPhasePairCompletion(uint8_t oscillator,
                                               uint8_t secondControlRead,
                                               Rastan_DocWritePlan *plan);

    bool Rastan_DocIrqPlanSfxBaseCompletion(uint8_t oscillator,
                                             Rastan_SfxIrqState *state,
                                             Rastan_DocWritePlan *plan);

    bool Rastan_DocIrqHandleSfxTail(uint8_t oscillator,
                                     uint8_t secondBaseControlRead,
                                     Rastan_SfxIrqState *state,
                                     Rastan_SfxCopyChunk0302 copyChunk0302,
                                     void *copyUser,
                                     Rastan_DocWritePlan *plan,
                                     bool *slotFreedOut);

#ifdef __cplusplus
}
#endif

#endif
