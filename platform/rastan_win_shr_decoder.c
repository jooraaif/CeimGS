/*
 CeimGS - Super Hi-Res display decoding

 Convert native 320-mode pixels and per-row palettes into BGRA output.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_win_shr_decoder.h"

#include <stdint.h>

static int overlaps(const uint8_t *a, size_t n, const uint8_t *b, size_t m)
{
    const uintptr_t aa = (uintptr_t)a;
    const uintptr_t bb = (uintptr_t)b;
    if (aa <= bb)
        return (bb - aa) < n;
    return (aa - bb) < m;
}

RastanWinShrDecodeResult Rastan_WinDecodeShr320Bgra(
    const uint8_t *bankE1, size_t bankSize,
    uint8_t *bgra, size_t bgraSize, size_t outputStride)
{
    size_t y;
    const size_t rowBytes = RASTAN_WIN_SHR_WIDTH * RASTAN_WIN_SHR_BYTES_PER_PIXEL;
    const size_t needed = (RASTAN_WIN_SHR_HEIGHT - 1u) * outputStride + rowBytes;
    if (bankE1 == NULL || bgra == NULL ||
        bankSize < RASTAN_WIN_SHR_BANK_SIZE || outputStride < rowBytes ||
        outputStride > (SIZE_MAX - rowBytes) / (RASTAN_WIN_SHR_HEIGHT - 1u) ||
        bgraSize < needed)
        return RASTAN_WIN_SHR_DECODE_INVALID_BUFFER;
    if (overlaps(bankE1, bankSize, bgra, bgraSize))
        return RASTAN_WIN_SHR_DECODE_OVERLAPPING_BUFFERS;

    /* Validate all lines before the first output byte changes. */
    for (y = 0u; y < RASTAN_WIN_SHR_HEIGHT; ++y)
    {
        if ((bankE1[0x9D00u + y] & 0x80u) != 0u)
            return RASTAN_WIN_SHR_DECODE_UNSUPPORTED_640_MODE;
    }

    for (y = 0u; y < RASTAN_WIN_SHR_HEIGHT; ++y)
    {
        const size_t palette = 0x9E00u + (size_t)(bankE1[0x9D00u + y] & 15u) * 32u;
        const uint8_t *screen = bankE1 + 0x2000u + y * 160u;
        uint8_t *line = bgra + y * outputStride;
        size_t x;
        for (x = 0u; x < 160u; ++x)
        {
            const uint8_t packed = screen[x];
            size_t half;
            for (half = 0u; half < 2u; ++half)
            {
                const unsigned index = half == 0u ? (unsigned)(packed >> 4u) :
                                                      (unsigned)(packed & 15u);
                const size_t color = palette + (size_t)index * 2u;
                const uint16_t rgb = (uint16_t)bankE1[color] |
                                     (uint16_t)((uint16_t)bankE1[color + 1u] << 8u);
                uint8_t *p = line + (x * 2u + half) * 4u;
                p[0] = (uint8_t)((rgb & 15u) * 17u);       /* blue */
                p[1] = (uint8_t)(((rgb >> 4u) & 15u) * 17u); /* green */
                p[2] = (uint8_t)(((rgb >> 8u) & 15u) * 17u); /* red */
                p[3] = 255u;
            }
        }
    }
    return RASTAN_WIN_SHR_DECODE_OK;
}
