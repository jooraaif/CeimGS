/*
 CeimGS - Ending initial screen

 Prepare the original ending sequence display.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_end_initial_screen.h"
#include "rastan_end_panorama.h"

#include <string.h>

static const uint16_t kUpperFill[RASTAN_END_FILL_ROWS] = {
    0x8888,0x8888,0x9999,0x8888,0x9999,0x9999,0xAAAA,0x9999,0xAAAA,0xAAAA,0xBBBB,0xAAAA,
    0xBBBB,0xBBBB,0x8888,0xBBBB,0x8888,0x8888,0x9999,0x8888,0x9999,0x9999,0xAAAA,0x9999,
    0xAAAA,0xAAAA,0xBBBB,0xAAAA,0xBBBB,0xBBBB,0x8888,0xBBBB,0x8888,0x8888,0x9999,0x8888,
    0x9999,0x9999,0xAAAA,0x9999,0xAAAA,0xAAAA,0xBBBB,0xAAAA,0xBBBB,0xBBBB,0x8888,0xBBBB,
    0x8888,0x8888,0x9999,0x8888,0x9999,0x9999,0xAAAA,0x9999,0xAAAA,0xAAAA,0xBBBB,0xAAAA,
    0xBBBB,0xBBBB,0x8888,0xBBBB,0x8888,0x8888,0x9999,0x8888,0x9999,0x9999,0x9999,0x9999
};

const uint16_t *Rastan_EndUpperFillWords(size_t *count)
{
    if (count)
        *count = RASTAN_END_FILL_ROWS;
    return kUpperFill;
}

void Rastan_EndInitialScreenPlan(RastanEndInitialScreenPlan *out)
{
    if (!out)
        return;
    out->c035_and_mask = 0xFFE7u;
    out->c035_or_mask = 0x0018u;
    out->panorama_seed = 0x01C0u;
    out->tail_clear_start = 0x9D00u;
    out->tail_clear_bytes = 0x0300u;
    out->tail_copy_source = 0x8000u;
    out->tail_copy_destination = 0x9D00u;
    out->tail_copy_bytes = 0x0300u;
}

int Rastan_EndBuildInitialScreen(const uint8_t *endpic,
                                      size_t endpicSize,
                                      const uint8_t bank04[0x10000],
                                      const uint8_t bank05[0x10000],
                                      uint8_t bank00[0x10000],
                                      uint8_t bank01[0x10000],
                                      uint8_t visibleE1[0x10000],
                                      uint16_t *panoramaState)
{
    unsigned row, word;
    uint16_t state;
    if (!endpic || !bank04 || !bank05 || !bank00 || !bank01 || !visibleE1 || !panoramaState)
        return 0;
    if (endpicSize < 0x8300u)
        return 0;

    /* $0101..$0116: clear the complete $9D00..$9FFF control/palette tail. */
    memset(visibleE1 + 0x9D00u, 0, 0x0300u);

    /* $0117..$0133: 72 rows, each filled by 80 copies of one END-local word.
       Pass 80 already proves the equivalent row geometry $2000 + row*$A0. */
    for (row = 0; row < RASTAN_END_FILL_ROWS; ++row)
    {
        const uint16_t v = kUpperFill[row];
        const size_t dst = 0x2000u + (size_t)row * 0x00A0u;
        for (word = 0; word < 80u; ++word)
        {
            bank01[dst + word * 2u] = (uint8_t)(v & 0xFFu);
            bank01[dst + word * 2u + 1u] = (uint8_t)(v >> 8);
        }
    }

    /* $0134..$013C: seed and invoke Pass 104's already-owned viewport. */
    state = 0x01C0u;
    if (!Rastan_EndPanoramaWindow(bank04, bank05, state, bank00))
        return 0;
    *panoramaState = state;

    /* $0148..$0153: ENDPIC tail -> visible SHR control/palette tail. */
    memcpy(visibleE1 + 0x9D00u, endpic + 0x8000u, 0x0300u);
    return 1;
}
