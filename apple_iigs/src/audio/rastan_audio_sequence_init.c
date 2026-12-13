/*
 CeimGS - Audio sequence initialization

 Initialize music sequence state and playback preparation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_audio_sequence_init.h"

#include <string.h>

bool Rastan_BuildAudioSequenceInit(uint16_t pointerLow,
                                        uint16_t packedBankState,
                                        uint8_t firstStreamByte,
                                        uint8_t soundAccessByte,
                                        uint16_t c023Before,
                                        const uint16_t scbWordsBefore[RAST_AUDIO_INIT_SCB_WORDS],
                                        Rastan_AudioSequenceState *state,
                                        Rastan_AudioSequenceInitPlan *plan)
{
    unsigned pass, reg, i;
    size_t n = 0;

    if (state == NULL || plan == NULL || scbWordsBefore == NULL)
    {
        return false;
    }

    memset(state, 0, sizeof(*state));
    memset(plan, 0, sizeof(*plan));

    state->streamPointerLow = pointerLow;
    state->packedBankState = packedBankState;
    state->restartPointerLow = pointerLow;
    state->restartPackedBankState = packedBankState;

    /* $000E: low byte of [DP $72], then INC A in 16-bit mode. */
    state->eventCountdown = (uint16_t)((uint16_t)firstStreamByte + 1u);
    state->streamPointerLow = (uint16_t)(state->streamPointerLow + 1u);

    plan->soundAccessByte = soundAccessByte;
    for (pass = 0; pass < 2; ++pass)
    {
        for (reg = 0xA0; reg <= 0xBF; ++reg)
        {
            plan->controlWrites[n].reg = (uint8_t)reg;
            plan->controlWrites[n].value = 0x01;
            ++n;
        }
    }
    plan->controlWriteCount = n;

    for (i = 0; i < RAST_AUDIO_INIT_RAMP_PAIRS; ++i)
    {
        state->rampDelta[i] = 0;
    }

    plan->c023After = (uint16_t)(c023Before | 0x0002u);
    for (i = 0; i < RAST_AUDIO_INIT_SCB_WORDS; ++i)
    {
        plan->scbWordsAfter[i] = (uint16_t)(scbWordsBefore[i] | 0x0040u);
    }

    state->cadenceCounter = 5;
    return true;
}
