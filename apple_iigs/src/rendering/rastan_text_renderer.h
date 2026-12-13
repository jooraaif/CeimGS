/*
 CeimGS - Text rendering interface

 Types and declarations for text rendering.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_TEXT_RENDERER_H
#define RASTAN_TEXT_RENDERER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_TEXT_CHARACTER_COUNT = 128,
    RASTAN_TEXT_GLYPH_COUNT = 50,
    RASTAN_TEXT_GLYPH_BYTES = 28,
    RASTAN_TEXT_VISIBLE_ROWS = 7,
    RASTAN_TEXT_CELL_ROWS = 8,
    RASTAN_TEXT_CELL_WIDTH_BYTES = 4,
    RASTAN_TEXT_C035 = 0xE0C035u
};

typedef uint8_t (*RastanTextRead8)(uint32_t address, void *user);
typedef void (*RastanTextWrite8)(uint32_t address, uint8_t value, void *user);

typedef struct RastanTextRendererIo
{
    RastanTextRead8 read8;
    RastanTextWrite8 write8;
    void *user;
} RastanTextRendererIo;

uint8_t Rastan_TextGlyphIndex(uint8_t character);
const uint8_t *Rastan_TextGlyphRecord(uint8_t glyphIndex);

bool Rastan_TextRenderCounted(
    const RastanTextRendererIo *io,
    uint16_t sourceAddress,
    uint16_t *horizontalBytePosition,
    uint16_t rowIndex,
    uint16_t glyphAndMask);

#ifdef __cplusplus
}
#endif

#endif
