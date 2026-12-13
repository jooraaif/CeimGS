/*
 CeimGS - Flying pest waves interface

 Types and declarations for flying pest waves.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PEST_WAVE_H
#define RASTAN_PEST_WAVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../dcb/rastan_dcb_runtime.h"

enum
{
    RASTAN_PEST_WAVE_PC = 0xC26F,
    RASTAN_PEST_WAVE_CONSTRUCTOR_PC = 0xC2F9,
    RASTAN_PEST_WAVE_TYPE = 0x005E,
    RASTAN_PEST_WAVE_EXISTING_VARIANT = 0x0018,
    RASTAN_PEST_WAVE_RAW_SELECTOR = 0x001A,
    RASTAN_PEST_WAVE_COUNT = 10,
    RASTAN_PEST_WAVE_INTEGRITY_START = 0xC867,
    RASTAN_PEST_WAVE_INTEGRITY_WORDS = 0x0232,
    RASTAN_PEST_WAVE_INTEGRITY_SENTINEL = 0xCCCB
};

extern const uint16_t g_rastanPestWaveOffsetX[RASTAN_PEST_WAVE_COUNT];
extern const uint16_t g_rastanPestWaveOffsetY[RASTAN_PEST_WAVE_COUNT];

/*
 * Shipping constructor scratch published by $02:C2F9 before/around $3807.
 * These words are retained because $C5F5 is the one-shot guard consumed by
 * the raw-$1A first-update integrity path in the released $5E handler.
 */
typedef struct RastanPestWaveScratch
{
    uint16_t rawC5ED; /* staged X */
    uint16_t rawC5EF; /* staged Y */
    uint16_t rawC5F1; /* raw selector $001A */
    uint16_t rawC5F3; /* link/constructor lane $0000 */
    uint16_t rawC5F5; /* first-update integrity guard $FFFF */
} RastanPestWaveScratch;

typedef struct RastanPestWaveResult
{
    uint16_t removedExisting;
    uint16_t spawnAttempts;
    uint16_t spawned;
    bool hostAllocatorSaturated;
} RastanPestWaveResult;

/*
 * Retail $02:C26F + private wave constructor $02:C2F9.
 *
 * The existing global DCB facade supplies the shipping first-free allocator,
 * high-water count, inactive sentinel, and raw $6C counter semantics.
 */
RastanPestWaveResult Rastan_PestWaveTrigger(
    uint16_t viewX,
    uint16_t viewY,
    RastanPestWaveScratch *scratch);

/*
 * Clean-image branch of the raw-$1A first-update bank-$03 integrity probe.
 * The mismatch side effects remain protection-specific and are not modeled by
 * this gameplay owner. On the released RASTAN2 bank image this probe matches.
 */
bool Rastan_PestWaveIntegrityProbe(
    const uint8_t *bank03,
    size_t bank03Size,
    uint16_t *folded,
    uint16_t *sentinel);

#endif
