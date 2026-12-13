/*
 CeimGS - Resource compression interface

 Status values and bounded LZW encoding and decoding interfaces.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_LZW_H
#define RASTAN_LZW_H

#include <stddef.h>
#include <stdint.h>

typedef enum RastanLzwStatus
{
    RAST_LZW_OK = 0,
    RAST_LZW_BAD_ARGUMENT,
    RAST_LZW_BAD_FIRST_CODE,
    RAST_LZW_INVALID_CODE,
    RAST_LZW_INPUT_TRUNCATED,
    RAST_LZW_OUTPUT_FULL,
    RAST_LZW_TRAILING_BYTES
} RastanLzwStatus;

/*
 * Final-game whole-file LZW format.
 *
 * Bit stream:
 *   least-significant-bit first
 *
 * Codes:
 *   0..255   literal bytes
 *   256      CLEAR
 *   257      EOI
 *   258..    dictionary
 *
 * Decoder width:
 *   starts at 9 bits
 *   grows to 10/11/12 after next decoder code reaches 512/1024/2048.
 *
 * Encoder width:
 *   because the encoder dictionary is one phrase ahead of the decoder,
 *   it grows only after next encoder code becomes > 512/1024/2048.
 *
 * Dictionary maximum:
 *   4096 codes; when full, the shipping encoder emits CLEAR and resets.
 */

RastanLzwStatus Rastan_LzwDecode(
    const uint8_t *src,
    size_t srcSize,
    uint8_t *dst,
    size_t dstCapacity,
    size_t *dstSize);

/*
 * Decode one LZW stream from the start of a larger resident memory window.
 * This is the exact integration shape needed by RASTAN.SYSTEM $00:2B29:
 * decoding stops at EOI and srcUsed reports the number of physical source
 * bytes consumed; bytes after that stream are intentionally ignored.
 */
RastanLzwStatus Rastan_LzwDecodePrefix(
    const uint8_t *src,
    size_t srcSize,
    uint8_t *dst,
    size_t dstCapacity,
    size_t *dstSize,
    size_t *srcUsed);

RastanLzwStatus Rastan_LzwEncode(
    const uint8_t *src,
    size_t srcSize,
    uint8_t *dst,
    size_t dstCapacity,
    size_t *dstSize);

#endif
