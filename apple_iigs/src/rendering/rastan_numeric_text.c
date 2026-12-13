/*
 CeimGS - Numeric text rendering

 Reconstruct native numeric formatting and display routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_numeric_text.h"

#include <string.h>

static uint16_t pack_bcd4(uint16_t value)
{
    uint16_t thousands = (uint16_t)((value / 1000u) % 10u);
    uint16_t hundreds = (uint16_t)((value / 100u) % 10u);
    uint16_t tens = (uint16_t)((value / 10u) % 10u);
    uint16_t ones = (uint16_t)(value % 10u);
    return (uint16_t)((thousands << 12) | (hundreds << 8) | (tens << 4) | ones);
}

static uint8_t high_digit(uint8_t digit)
{
    return (uint8_t)(RASTAN_APPLE_ZERO + digit);
}

RastanDecimalSplit Rastan_SplitDecimalU16(uint16_t value)
{
    RastanDecimalSplit split;
    split.tenThousands = (uint16_t)(value / 10000u);
    split.packedLow4 = pack_bcd4((uint16_t)(value % 10000u));
    return split;
}

int Rastan_FormatNumericText(RastanDecimalSplit split,
                                  uint16_t formatWord,
                                  RastanNumericText *out)
{
    uint8_t width;
    uint8_t digits[RASTAN_NUMERIC_MAX_DIGITS];
    unsigned start;
    unsigned i;

    if (out == 0)
        return 0;
    memset(out, 0, sizeof(*out));

    width = (uint8_t)formatWord;
    if (width < 1u || width > RASTAN_NUMERIC_MAX_DIGITS)
        return 0;
    if (split.tenThousands > 9u)
        return 0;

    digits[0] = (uint8_t)split.tenThousands;
    digits[1] = (uint8_t)((split.packedLow4 >> 12) & 0x0Fu);
    digits[2] = (uint8_t)((split.packedLow4 >> 8) & 0x0Fu);
    digits[3] = (uint8_t)((split.packedLow4 >> 4) & 0x0Fu);
    digits[4] = (uint8_t)(split.packedLow4 & 0x0Fu);
    for (i = 0; i < RASTAN_NUMERIC_MAX_DIGITS; ++i)
    {
        if (digits[i] > 9u)
            return 0;
    }

    start = RASTAN_NUMERIC_MAX_DIGITS - width;
    out->length = width;
    out->rendererAddress = 0xCFBBu;
    for (i = 0; i < width; ++i)
        out->text[i] = high_digit(digits[start + i]);

    if ((formatWord & RASTAN_NUMERIC_FIXED_FLAG) == 0u)
    {
        for (i = 0; i + 1u < width; ++i)
        {
            if (out->text[i] != RASTAN_APPLE_ZERO)
                break;
            out->text[i] = RASTAN_APPLE_SPACE;
        }
    }
    return 1;
}

int Rastan_FormatU16(uint16_t value,
                          uint16_t formatWord,
                          RastanNumericText *out)
{
    return Rastan_FormatNumericText(Rastan_SplitDecimalU16(value),
                                         formatWord,
                                         out);
}
