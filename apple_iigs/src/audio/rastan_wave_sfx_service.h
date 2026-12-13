/*
 CeimGS - Wavetable sound effects interface

 Types and declarations for wavetable sound effects.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_WAVE_SFX_SERVICE_H
#define RASTAN_WAVE_SFX_SERVICE_H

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
    RASTAN_WAVE_SFX_MAX_DOC_WRITES = 15
};
#define RASTAN_WAVE_SFX_RETAIL_ADDRESS UINT32_C(0x0301B1)

typedef struct RastanWaveSfxGates
{
    uint16_t raw2A23;
    uint16_t raw9D2B;
} RastanWaveSfxGates;

/* Retain the native register inputs alongside the accepted allocation
 * and DOC writes. This exposes priority rejection/preemption without
 * requiring a platform mixer to reinterpret the original request. */
    typedef struct RastanWaveSfxPlan
    {
        uint16_t rawA;
        uint16_t rawX;
        uint16_t rawY;
        uint16_t effectiveX;
        uint8_t slot;
        uint16_t maskedPriority;
        uint16_t oscillatorBase;
        bool preempted;
        uint16_t acceptedX;
        uint16_t acceptedY;
        size_t docWriteCount;
        RastanDocWrite docWrites[RASTAN_WAVE_SFX_MAX_DOC_WRITES];
    } RastanWaveSfxPlan;

    typedef enum RastanWaveSfxResult
    {
        RAST_WAVE_SFX_DISABLED = 0,
        RAST_WAVE_SFX_SLOT_REJECTED,
        RAST_WAVE_SFX_PRIORITY_REJECTED,
        RAST_WAVE_SFX_ACCEPTED
    } RastanWaveSfxResult;

    typedef void (*RastanWaveSfxSinkFn)(
    uint16_t dcb,
    RastanWaveSfxResult result,
    const RastanWaveSfxPlan *plan,
    void *user);

    typedef struct RastanWaveSfxRawAdapter
    {
        RastanSfxState *sharedState;
        RastanWaveSfxGates gates;
        RastanWaveSfxSinkFn sink;
        void *sinkUser;
    } RastanWaveSfxRawAdapter;

    RastanWaveSfxResult Rastan_WaveSfxSubmit(
    RastanWaveSfxRawAdapter *adapter,
    uint16_t dcb,
    uint16_t a,
    uint16_t x,
    uint16_t y,
    RastanWaveSfxPlan *planOut);

    void Rastan_WaveSfxRawDcbCallback(
    uint16_t dcb,
    uint16_t a,
    uint16_t x,
    uint16_t y,
    void *user);

#ifdef __cplusplus
}
#endif

#endif
