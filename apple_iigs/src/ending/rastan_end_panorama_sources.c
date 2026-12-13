/*
 CeimGS - Ending panorama sources

 Resolve the source data used to construct the ending panorama.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_end_panorama_sources.h"

#include <string.h>

int Rastan_EndBuildPanoramaSources(const uint8_t *endpic,
                                        size_t endpicSize,
                                        uint8_t *bank04,
                                        size_t bank04Size,
                                        uint8_t *bank05,
                                        size_t bank05Size)
{
    unsigned row;
    uint16_t x;
    uint16_t patch;

    if (!endpic || !bank04 || !bank05)
        return 0;
    if (endpicSize < 0x8000u || bank04Size < 0xC000u || bank05Size < 0x10000u)
        return 0;

    /* $0157..$01B4: 128 records, each $0180 bytes.
       [0..$7F]   = ENDPIC[$4000 + row*$80]
       [$80..$FF] = the same 128 bytes again
       [$100..17F]= ENDPIC[$0000 + row*$80] */
    for (row = 0; row < 128u; ++row)
    {
        const size_t hi = 0x4000u + (size_t)row * 0x80u;
        const size_t lo = (size_t)row * 0x80u;
        const size_t dst = (size_t)row * 0x180u;
        memcpy(bank04 + dst, endpic + hi, 0x80u);
        memcpy(bank04 + dst + 0x80u, endpic + hi, 0x80u);
        memcpy(bank04 + dst + 0x100u, endpic + lo, 0x80u);
    }

    /* $01B5..$01BE: A=$BFFF, X=Y=0, MVN $05,$04.
       With the commercial operand order this copies source bank $04 to
       destination bank $05, exactly $C000 bytes. */
    memcpy(bank05, bank04, 0xC000u);

    /* $01C1..$01F9.  Preserve the released X lifetime literally.
       After MVN, X=$C000.  Each four-pass group uses LDA $017F,X / LSR to
       seed Carry before resetting X to zero and rotating $0180 bytes.
       Do not normalize this into an idealized per-record nibble shift. */
    x = 0xC000u;
    patch = 0u;
    while (patch < 0xC000u)
    {
        unsigned pass;
        for (pass = 0; pass < 4u; ++pass)
        {
            const uint16_t seedAddress = (uint16_t)(0x017Fu + x);
            unsigned carry = bank05[seedAddress] & 1u;

            x = 0u;
            while (x < 0x0180u)
            {
                const uint16_t address = (uint16_t)(patch + x);
                const uint8_t value = bank05[address];
                const unsigned nextCarry = value & 1u;
                bank05[address] = (uint8_t)((value >> 1) | (carry << 7));
                carry = nextCarry;
                ++x;
            }
        }
        patch = (uint16_t)(patch + 0x0180u);
    }

    return 1;
}
