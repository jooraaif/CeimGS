/*
 CeimGS - Ending credit pixels interface

 Types and declarations for ending credit pixels.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_END_CREDIT_PIXELS_H
#define RASTAN_END_CREDIT_PIXELS_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
uint8_t Rastan_EndCreditEraseByte(uint8_t current, uint8_t glyph);
int Rastan_EndCreditDraw(uint8_t *bank01, size_t bank_bytes, uint16_t address,
                              uint16_t clip_y, const char *text, uint16_t c035_in,
                              uint16_t *c035_out);
int Rastan_EndCreditErase(uint8_t *bank01, size_t bank_bytes, uint16_t address,
                               const char *text);
#ifdef __cplusplus
}
#endif
#endif
