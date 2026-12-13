/*
 CeimGS - Audio services interface

 Declarations and interfaces for the reconstructed routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_AUDIO_SERVICES_H
#define RASTAN_AUDIO_SERVICES_H

#include <stdint.h>

#include "rastan_sfx_service.h"
#include "rastan_wave_sfx_service.h"

#ifdef __cplusplus
extern "C"
{
#endif

typedef struct RastanAudioServices
{
    RastanSfxRawAdapter *sampled;
    RastanWaveSfxRawAdapter *wave;
} RastanAudioServices;

    int Rastan_AudioSubmitSampled(
    const RastanAudioServices *services,
    uint16_t dcb,
    uint16_t a,
    uint16_t x,
    uint16_t y);

    int Rastan_AudioSubmitWave(
    const RastanAudioServices *services,
    uint16_t dcb,
    uint16_t a,
    uint16_t x,
    uint16_t y);

    int Rastan_AudioSubmitRetailService(
    const RastanAudioServices *services,
    uint16_t dcb,
    uint32_t address,
    uint16_t a,
    uint16_t x,
    uint16_t y);

    void Rastan_AudioSampledDcbCallback(
    uint16_t dcb, uint16_t a, uint16_t x, uint16_t y, void *user);
    void Rastan_AudioWaveDcbCallback(
    uint16_t dcb, uint16_t a, uint16_t x, uint16_t y, void *user);

#ifdef __cplusplus
}
#endif

#endif
