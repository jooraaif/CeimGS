/*
 CeimGS - Ending initial screen interface

 Types and declarations for ending initial screen.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_END_INITIAL_SCREEN_H
#define RASTAN_END_INITIAL_SCREEN_H

#include <stddef.h>
#include <stdint.h>

#define RASTAN_END_FILL_ROWS 72u

/* Retail END helper $0F:00F6.  Pass 104 remains the owner of the lower panorama
   window copy; this module owns the surrounding initial-screen sequencing and
   the exact 72-word upper-band fill table. */
typedef struct RastanEndInitialScreenPlan
{
    uint16_t c035_and_mask;
    uint16_t c035_or_mask;
    uint16_t panorama_seed;
    uint16_t tail_clear_start;
    uint16_t tail_clear_bytes;
    uint16_t tail_copy_source;
    uint16_t tail_copy_destination;
    uint16_t tail_copy_bytes;
} RastanEndInitialScreenPlan;

const uint16_t *Rastan_EndUpperFillWords(size_t *count);
void Rastan_EndInitialScreenPlan(RastanEndInitialScreenPlan *out);

int Rastan_EndBuildInitialScreen(const uint8_t *endpic,
                                      size_t endpicSize,
                                      const uint8_t bank04[0x10000],
                                      const uint8_t bank05[0x10000],
                                      uint8_t bank00[0x10000],
                                      uint8_t bank01[0x10000],
                                      uint8_t visibleE1[0x10000],
                                      uint16_t *panoramaState);

#endif
