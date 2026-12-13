/*
 CeimGS - Audio services

 Bind reconstructed audio requests to service callbacks.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_audio_services.h"

int Rastan_AudioSubmitSampled(
    const RastanAudioServices *services,
    uint16_t dcb, uint16_t a, uint16_t x, uint16_t y)
{
    if (services == NULL || services->sampled == NULL)
        return 0;
    (void)Rastan_SfxSubmit(services->sampled, dcb, a, x, y, NULL);
    return 1;
}

int Rastan_AudioSubmitWave(
    const RastanAudioServices *services,
    uint16_t dcb, uint16_t a, uint16_t x, uint16_t y)
{
    if (services == NULL || services->wave == NULL)
        return 0;
    (void)Rastan_WaveSfxSubmit(services->wave, dcb, a, x, y, NULL);
    return 1;
}

int Rastan_AudioSubmitRetailService(
    const RastanAudioServices *services,
    uint16_t dcb,
    uint32_t address,
    uint16_t a,
    uint16_t x,
    uint16_t y)
{
    if (address == RASTAN_SFX_RETAIL_ADDRESS)
        return Rastan_AudioSubmitSampled(services, dcb, a, x, y);
    if (address == RASTAN_WAVE_SFX_RETAIL_ADDRESS)
        return Rastan_AudioSubmitWave(services, dcb, a, x, y);
    return 0;
}

void Rastan_AudioSampledDcbCallback(
    uint16_t dcb, uint16_t a, uint16_t x, uint16_t y, void *user)
{
    (void)Rastan_AudioSubmitSampled(
        (const RastanAudioServices *)user, dcb, a, x, y);
}

void Rastan_AudioWaveDcbCallback(
    uint16_t dcb, uint16_t a, uint16_t x, uint16_t y, void *user)
{
    (void)Rastan_AudioSubmitWave(
        (const RastanAudioServices *)user, dcb, a, x, y);
}
