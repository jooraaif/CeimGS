/*
 CeimGS - Ending panorama

 Reconstruct panorama presentation and movement.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_end_panorama.h"
#include <string.h>

enum { RECORD = 0x0180, VIEW = 0x00A0, ROWS = 128, DEST = 0x4D00 };

/* The panorama uses two source banks selected by the low state bit.
 * The remaining bits choose a byte window within each 384-byte row.
 * Copy only the 160-byte visible slice; no general sprite composition
 * or gameplay scrolling is needed for this particular sequence. */
int Rastan_EndPanoramaWindow(const uint8_t bank04[0x10000],
                                  const uint8_t bank05[0x10000],
                                  uint16_t state,
                                  uint8_t bank00[0x10000])
{
    const uint8_t *src;
    unsigned off = (unsigned)(state >> 1), r;
    if (off + VIEW > RECORD)
        return 0;
    src = (state & 1u) ? bank05 : bank04;
    for (r = 0; r < ROWS; r++)
        memcpy(bank00 + DEST + r*VIEW, src + r*RECORD + off, VIEW);
    return 1;
}

uint16_t Rastan_EndPanoramaRetailSeed(void){ return 0x01C0u; }

int Rastan_EndPanoramaStep(const uint8_t bank04[0x10000],
                                const uint8_t bank05[0x10000],
                                uint16_t *state,
                                uint8_t bank00[0x10000])
{
    uint16_t s;
    if (!state)
        return 0;
    s = *state;
    if (!Rastan_EndPanoramaWindow(bank04, bank05, s, bank00))
        return 0;
    s = (uint16_t)(s - 1u);
    if ((int16_t)s < 0)
        s = 0x00FFu;
    *state = s;
    return 1;
}
