/*
 CeimGS - Ending palette transitions interface

 Types and declarations for ending palette transitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_END_PALETTE_H
#define RASTAN_END_PALETTE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { RASTAN_END_PALETTE_WORDS = 26 };
typedef struct RastanEndPaletteRamp
{
    uint16_t raw_a2;
    uint16_t raw_a4;
    uint16_t words[RASTAN_END_PALETTE_WORDS];
} RastanEndPaletteRamp;
typedef struct RastanEndPaletteWord
{
    uint16_t address;
    uint16_t value;
} RastanEndPaletteWord;
typedef struct RastanEndPalettePublish
{
    RastanEndPaletteWord word[RASTAN_END_PALETTE_WORDS];
} RastanEndPalettePublish;

void Rastan_EndPaletteInit(RastanEndPaletteRamp *s);
int Rastan_EndPaletteStep(RastanEndPaletteRamp *s, uint16_t scroll_state);
void Rastan_EndPaletteBuildPublish(const RastanEndPaletteRamp *s,
                                        RastanEndPalettePublish *out);
const uint16_t *Rastan_EndPaletteAddresses(void);
const uint16_t *Rastan_EndPaletteSource(void);
#ifdef __cplusplus
}
#endif
#endif
