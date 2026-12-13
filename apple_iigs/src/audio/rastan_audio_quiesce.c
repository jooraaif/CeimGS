/*
 CeimGS - Audio quiescence

 Coordinate original audio stop and reset operations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_audio_quiesce.h"

#include <string.h>

static bool negative_word(uint16_t value)
{
    return (value & 0x8000u) != 0u;
}

void Rastan_AudioBeginQuiesce(
    RastanAudioTransitionState *state,
    RastanAudioQuiescePlan *planOut)
{
    int i;

    if (planOut != 0)
        memset(planOut, 0, sizeof(*planOut));
    if (state == 0)
        return;

    if (negative_word(state->raw74))
        return;

    state->raw74 = 0xFFFFu;
    for (i = RASTAN_AUDIO_CHANNEL_COUNT - 1; i >= 0; --i)
    {
        if (state->channelWord1[i] == 0u)
        {
            state->channelWord0[i] >>= 1;
            state->channelWord1[i] = 0xFF80u;
            if (planOut != 0)
            {
                size_t n = planOut->writeCount++;
                planOut->writes[n].channel = (uint8_t)i;
                planOut->writes[n].channelWord0 = state->channelWord0[i];
                planOut->writes[n].channelWord1 = 0xFF80u;
            }
        }
    }
}

bool Rastan_AudioSequenceIsSettled(const RastanAudioTransitionState *state)
{
    unsigned i;
    if (state == 0)
        return false;
    for (i = 0u; i < RASTAN_AUDIO_CHANNEL_COUNT; ++i)
    {
        if (state->channelWord1[i] != 0u)
            return false;
    }
    return true;
}

void Rastan_AudioSfxStabilityInit(RastanAudioSfxStability *stability)
{
    if (stability == 0)
        return;
    stability->slot = RASTAN_SFX_SLOT_COUNT - 1;
    stability->baseline = 0u;
    stability->equalComparisons = 0u;
    stability->baselineValid = false;
    stability->settled = false;
}

static void advance_slot(RastanAudioSfxStability *stability)
{
    --stability->slot;
    stability->baseline = 0u;
    stability->equalComparisons = 0u;
    stability->baselineValid = false;
    if (stability->slot < 0)
        stability->settled = true;
}

bool Rastan_AudioSfxStabilityObserve(
    RastanAudioSfxStability *stability,
    const RastanSfxState *sfx)
{
    uint16_t current;

    if (stability == 0 || sfx == 0)
        return false;
    if (stability->settled)
        return true;

    current = sfx->slotWord0[stability->slot];
    if (negative_word(current))
    {
        advance_slot(stability);
        return stability->settled;
    }

    if (!stability->baselineValid || current != stability->baseline)
    {
        stability->baseline = current;
        stability->baselineValid = true;
        stability->equalComparisons = 1u;
    }
    else
    {
        ++stability->equalComparisons;
    }

    if (stability->equalComparisons >= 0xFFFFu)
        advance_slot(stability);
    return stability->settled;
}

void Rastan_AudioHardReset(
    RastanAudioTransitionState *state,
    RastanSfxState *sfx,
    RastanAudioHardResetPlan *planOut)
{
    unsigned pass;
    unsigned reg;
    unsigned i;

    if (planOut != 0)
        memset(planOut, 0, sizeof(*planOut));
    if (state == 0 || sfx == 0)
        return;

    state->raw74 = 0xFFFFu;
    for (i = 0u; i < RASTAN_AUDIO_CHANNEL_COUNT; ++i)
        state->channelWord1[i] = 0u;

    if (planOut != 0)
    {
        for (pass = 0u; pass < RASTAN_AUDIO_HARD_RESET_DOC_PASSES; ++pass)
        {
            for (reg = RASTAN_AUDIO_HARD_RESET_DOC_FIRST;
                 reg <= RASTAN_AUDIO_HARD_RESET_DOC_LAST; ++reg)
            {
                size_t n = planOut->docWriteCount++;
                planOut->docWrites[n].reg = (uint8_t)reg;
                planOut->docWrites[n].value = 0x01u;
            }
        }
    }

    for (i = 0u; i < RASTAN_SFX_SLOT_COUNT; ++i)
        sfx->slotWord0[i] = 0xFFFFu;
}
