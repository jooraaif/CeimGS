/*
 CeimGS - Audio sequence initialization interface

 Declarations and interfaces for the reconstructed routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_AUDIO_SEQUENCE_INIT_H
#define RASTAN_AUDIO_SEQUENCE_INIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

enum
{
    RAST_AUDIO_INIT_CONTROL_WRITES = 64,
    RAST_AUDIO_INIT_RAMP_PAIRS = 7,
    RAST_AUDIO_INIT_SCB_WORDS = 4
};

    typedef struct Rastan_AudioInitControlWrite
    {
        uint8_t reg;
        uint8_t value;
    } Rastan_AudioInitControlWrite;

    typedef struct Rastan_AudioSequenceState
    {
        uint16_t streamPointerLow;      /* DP $72 */
        uint16_t packedBankState;       /* DP $74 */
        uint16_t eventCountdown;        /* DP $76 */
        uint16_t restartPointerLow;     /* $03:0EFB */
        uint16_t restartPackedBankState;/* $03:0EFD */
        uint16_t rampDelta[RAST_AUDIO_INIT_RAMP_PAIRS]; /* $0F0D + 2*i */
        uint16_t cadenceCounter;        /* DP $BE */
    } Rastan_AudioSequenceState;

    typedef struct Rastan_AudioSequenceInitPlan
    {
        uint8_t soundAccessByte;        /* raw $E1:00CA -> $E0:C03C publication */
        Rastan_AudioInitControlWrite controlWrites[RAST_AUDIO_INIT_CONTROL_WRITES];
        size_t controlWriteCount;
        uint16_t c023After;
        uint16_t scbWordsAfter[RAST_AUDIO_INIT_SCB_WORDS];
    } Rastan_AudioSequenceInitPlan;

    bool Rastan_BuildAudioSequenceInit(uint16_t pointerLow,
                                        uint16_t packedBankState,
                                        uint8_t firstStreamByte,
                                        uint8_t soundAccessByte,
                                        uint16_t c023Before,
                                        const uint16_t scbWordsBefore[RAST_AUDIO_INIT_SCB_WORDS],
                                        Rastan_AudioSequenceState *state,
                                        Rastan_AudioSequenceInitPlan *plan);

#ifdef __cplusplus
}
#endif

#endif
