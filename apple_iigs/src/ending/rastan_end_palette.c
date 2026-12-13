/*
 CeimGS - Ending palette transitions

 Reconstruct palette changes during the ending sequence.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_end_palette.h"
#include <string.h>

static const uint16_t kPaletteAddress[RASTAN_END_PALETTE_WORDS] = {
    0x9E10,0x9E12,0x9E14,0x9E16,0x9E30,0x9E32,0x9E34,0x9E36,
    0x9E50,0x9E52,0x9E54,0x9E56,0x9E70,0x9E72,0x9E74,0x9E76,
    0x9E90,0x9E92,0x9E94,0x9E96,0x9EB2,0x9ED2,0x9EF2,0x9F12,
    0x9F32,0x9F52
};
static const uint16_t kRampSource[RASTAN_END_PALETTE_WORDS] = {
    0x0FAF,0x0FBF,0x0FBF,0x0FCF,0x0EDF,0x0EDE,0x0EDE,0x0CEE,
    0x0DEF,0x0CEF,0x0CEF,0x0CEF,0x09FF,0x0AFF,0x0AFE,0x0AFD,
    0x0AFC,0x0BFC,0x0BFB,0x0BFA,0x0BF9,0x0CF9,0x0DF9,0x0EF9,
    0x0FF9,0x0FF8
};

void Rastan_EndPaletteInit(RastanEndPaletteRamp *s)
{
    if (!s)
        return;
    memset(s, 0, sizeof(*s));
    s->raw_a2 = 3;
    s->raw_a4 = 0x0016;
}

int Rastan_EndPaletteStep(RastanEndPaletteRamp *s, uint16_t scroll_state)
{
    int x;
    uint16_t y;
    uint16_t a = 0;
    if (!s)
        return 0;
    if (scroll_state >= 0x00B0u || (scroll_state & 0x000Fu) != 0x000Fu)
        return 0;
    if ((s->raw_a4 & 1u) || s->raw_a4 > 0x0016u || s->raw_a2 == 0)
        return 0;

    x = (int)s->raw_a4;
    while (x >= 0)
    {
        s->words[(unsigned)x / 2u] = kRampSource[(unsigned)x / 2u];
        x -= 2;
    }

    x = (int)s->raw_a4;
    y = s->raw_a2;
    do {
        unsigned wi = (unsigned)x / 2u;
        if (wi >= RASTAN_END_PALETTE_WORDS)
            return 0;
        a = kRampSource[wi];
        s->words[wi] = a;
        x += 2;
        --y;
    } while (y != 0);

    do {
        unsigned wi = (unsigned)x / 2u;
        if (wi >= RASTAN_END_PALETTE_WORDS)
            return 0;
        s->words[wi] = a;
        x += 2;
    } while (x != 0x0034);

    s->raw_a4 = (uint16_t)(s->raw_a4 - 2u);
    s->raw_a2 = (uint16_t)(s->raw_a2 + 2u);
    return 1;
}

void Rastan_EndPaletteBuildPublish(const RastanEndPaletteRamp *s,
                                        RastanEndPalettePublish *out)
{
    if (!s || !out)
        return;
    for (unsigned i = 0; i < RASTAN_END_PALETTE_WORDS; i++)
    {
        out->word[i].address = kPaletteAddress[i];
        out->word[i].value = s->words[i];
    }
}

const uint16_t *Rastan_EndPaletteAddresses(void){return kPaletteAddress; }
const uint16_t *Rastan_EndPaletteSource(void){return kRampSource; }
