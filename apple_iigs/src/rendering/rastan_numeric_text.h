/*
 CeimGS - Numeric text rendering interface

 Types and declarations for numeric text rendering.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_NUMERIC_TEXT_H
#define RASTAN_NUMERIC_TEXT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_NUMERIC_MAX_DIGITS = 5,
    RASTAN_NUMERIC_FIXED_FLAG = 0x8000,
    RASTAN_APPLE_SPACE = 0xA0,
    RASTAN_APPLE_ZERO = 0xB0
};

typedef struct RastanDecimalSplit
{
    uint16_t packedLow4;      /* $D07D return A: packed BCD d3:d2:d1:d0. */
    uint16_t tenThousands;    /* $D07D return X: 0..6 for 0..65535. */
} RastanDecimalSplit;

typedef struct RastanNumericText
{
    uint8_t length;           /* Pascal length byte written at final $D194. */
    uint8_t text[RASTAN_NUMERIC_MAX_DIGITS];
    uint16_t rendererAddress; /* resident $02:CFBB trampoline */
} RastanNumericText;

/* Final $02:D07D binary-u16 -> five-digit decimal split. */
RastanDecimalSplit Rastan_SplitDecimalU16(uint16_t value);

/*
 * Final $02:CFC0 formatting semantics for shipping widths 1..5.
 * formatWord low byte is the digit count; bit15 set keeps leading zeroes,
 * bit15 clear converts leading zeroes to high-bit spaces while retaining the
 * final digit. Returns 1 for the supported retail domain, else 0.
 */
int Rastan_FormatNumericText(RastanDecimalSplit split,
                                  uint16_t formatWord,
                                  RastanNumericText *out);

/* Convenience composition of $D07D then $CFC0. */
int Rastan_FormatU16(uint16_t value,
                          uint16_t formatWord,
                          RastanNumericText *out);

#ifdef __cplusplus
}
#endif

#endif
