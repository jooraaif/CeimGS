/*
 CeimGS - Audio quiescence interface

 Declarations and interfaces for the reconstructed routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_AUDIO_QUIESCE_H
#define RASTAN_AUDIO_QUIESCE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rastan_sfx_service.h"

#ifdef __cplusplus
extern "C"
{
#endif

enum
{
    RASTAN_AUDIO_CHANNEL_COUNT = 7,
    RASTAN_AUDIO_HARD_RESET_DOC_PASSES = 2,
    RASTAN_AUDIO_HARD_RESET_DOC_FIRST = 0xA0,
    RASTAN_AUDIO_HARD_RESET_DOC_LAST = 0xBF,
    RASTAN_AUDIO_HARD_RESET_DOC_WRITE_COUNT = 64
};

    typedef struct RastanAudioTransitionState
    {
        uint16_t raw74;
        uint16_t channelWord0[RASTAN_AUDIO_CHANNEL_COUNT];
        uint16_t channelWord1[RASTAN_AUDIO_CHANNEL_COUNT];
    } RastanAudioTransitionState;

    typedef struct RastanAudioChannelWrite
    {
        uint8_t channel;
        uint16_t channelWord0;
        uint16_t channelWord1;
    } RastanAudioChannelWrite;

    typedef struct RastanAudioQuiescePlan
    {
        size_t writeCount;
        RastanAudioChannelWrite writes[RASTAN_AUDIO_CHANNEL_COUNT];
    } RastanAudioQuiescePlan;

    typedef struct RastanAudioSfxStability
    {
        int slot;
        uint16_t baseline;
        uint32_t equalComparisons;
        bool baselineValid;
        bool settled;
    } RastanAudioSfxStability;

    typedef struct RastanAudioHardResetPlan
    {
        size_t docWriteCount;
        RastanDocWrite docWrites[RASTAN_AUDIO_HARD_RESET_DOC_WRITE_COUNT];
    } RastanAudioHardResetPlan;

    void Rastan_AudioBeginQuiesce(
    RastanAudioTransitionState *state,
    RastanAudioQuiescePlan *planOut);

    bool Rastan_AudioSequenceIsSettled(
    const RastanAudioTransitionState *state);

    void Rastan_AudioSfxStabilityInit(
    RastanAudioSfxStability *stability);

    bool Rastan_AudioSfxStabilityObserve(
    RastanAudioSfxStability *stability,
    const RastanSfxState *sfx);

    void Rastan_AudioHardReset(
    RastanAudioTransitionState *state,
    RastanSfxState *sfx,
    RastanAudioHardResetPlan *planOut);

#ifdef __cplusplus
}
#endif

#endif
