/*
 CeimGS - HUD text rendering interface

 Types and declarations for hud text rendering.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_HUD_TEXT_H
#define RASTAN_HUD_TEXT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Portable model of final RASTAN2 $03:BD85.
 *
 * countedText is the resident Pascal-style high-bit string consumed by the
 * shipping routine.  xByte and row correspond to DP $20/$22.
 * bankE1 models the Apple IIgs visible SHR bank.  The routine writes five
 * rows of three bytes per character using the released 0-9/A-F glyph set.
 */
int Rastan_HudTextRender(uint8_t *bankE1,
                              size_t bankE1Size,
                              const uint8_t *countedText,
                              size_t countedTextSize,
                              uint16_t xByte,
                              uint16_t row);

const uint8_t *Rastan_HudTextGlyph(uint8_t ch);

#ifdef __cplusplus
}
#endif

#endif
