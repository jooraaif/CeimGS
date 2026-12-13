/*
 CeimGS - Super Hi-Res display interface

 Screen dimensions, output format and validated decoding interface.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_WIN_SHR_DECODER_H
#define RASTAN_WIN_SHR_DECODER_H

#include <stddef.h>
#include <stdint.h>

/* Apple IIgs 320-mode SHR, not a full Apple IIgs hardware emulator. */
enum
{
    RASTAN_WIN_SHR_WIDTH = 320,
    RASTAN_WIN_SHR_HEIGHT = 200,
       RASTAN_WIN_SHR_BYTES_PER_PIXEL = 4,
    RASTAN_WIN_SHR_BANK_SIZE = 65536
};

typedef enum RastanWinShrDecodeResult
{
    RASTAN_WIN_SHR_DECODE_OK = 0,
    RASTAN_WIN_SHR_DECODE_INVALID_BUFFER,
    RASTAN_WIN_SHR_DECODE_UNSUPPORTED_640_MODE,
    RASTAN_WIN_SHR_DECODE_OVERLAPPING_BUFFERS
} RastanWinShrDecodeResult;

/* Decode visible bank E1 to top-down BGRA8, including per-row SCB palette.
 * The destination is not mutated on any validation failure. The 640-pixel
 * mode is deliberately unsupported until its actual retail use is audited.
 * BGRA bytes are B,G,R,255; palette words are little-endian $0RGB. */
RastanWinShrDecodeResult Rastan_WinDecodeShr320Bgra(
    const uint8_t *bankE1, size_t bankSize,
    uint8_t *bgra, size_t bgraSize, size_t outputStride);

#endif
