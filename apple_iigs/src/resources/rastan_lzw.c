/*
 CeimGS - Original resource compression

 Encode and decode the original whole-file LZW format.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_lzw.h"

#include <string.h>

#define CLEAR_CODE 256u
#define EOI_CODE   257u
#define FIRST_CODE 258u
#define MAX_CODES  4096u

#define HASH_SIZE 8192u
#define HASH_EMPTY 0xFFFFu

typedef struct BitReader
{
    const uint8_t *src;
    size_t size;
    size_t pos;
    uint32_t bits;
    unsigned bitCount;
} BitReader;

typedef struct BitWriter
{
    uint8_t *dst;
    size_t capacity;
    size_t pos;
    uint32_t bits;
    unsigned bitCount;
} BitWriter;

/* The original packed stream is LSB-first: unread bits stay at the low
 * end of the accumulator. Code boundaries need not align to file bytes. */
static int ReadCode(BitReader *r, unsigned width, uint16_t *out)
{
    while (r->bitCount < width)
    {
        if (r->pos >= r->size)
            return 0;
        r->bits |= (uint32_t)r->src[r->pos++] << r->bitCount;
        r->bitCount += 8u;
    }

    *out = (uint16_t)(r->bits & ((1u << width) - 1u));
    r->bits >>= width;
    r->bitCount -= width;
    return 1;
}

static int WriteCode(BitWriter *w, uint16_t code, unsigned width)
{
    w->bits |= (uint32_t)code << w->bitCount;
    w->bitCount += width;

    while (w->bitCount >= 8u)
    {
        if (w->pos >= w->capacity)
            return 0;

        w->dst[w->pos++] = (uint8_t)(w->bits & 0xFFu);
        w->bits >>= 8u;
        w->bitCount -= 8u;
    }

    return 1;
}

static int FinishWriter(BitWriter *w)
{
    if (w->bitCount != 0u)
    {
        if (w->pos >= w->capacity)
            return 0;

        w->dst[w->pos++] = (uint8_t)(w->bits & 0xFFu);
        w->bits = 0u;
        w->bitCount = 0u;
    }

    return 1;
}

static RastanLzwStatus DecodeCore(
    const uint8_t *src,
    size_t srcSize,
    uint8_t *dst,
    size_t dstCapacity,
    size_t *dstSize,
    size_t *srcUsed,
    int requirePhysicalEof)
{
    /* A dictionary phrase is a previous phrase plus one byte. Following
     * prefix links expands it backwards, so the stack reverses that order
     * without storing thousands of separate variable-length strings. */
    uint16_t prefix[MAX_CODES];
    uint8_t suffix[MAX_CODES];
    uint8_t stack[MAX_CODES];

    BitReader r;
    unsigned width = 9u;
    uint16_t nextCode = FIRST_CODE;
    uint16_t oldCode = 0;
    uint8_t oldFirst = 0;
    int haveOld = 0;
    int firstPhysicalCode = 1;
    size_t outPos = 0;

    if (!src || !dst || !dstSize)
        return RAST_LZW_BAD_ARGUMENT;

    memset(&r, 0, sizeof(r));
    r.src = src;
    r.size = srcSize;

    for (;;)
    {
        uint16_t code;
        uint16_t work;
        size_t sp = 0;
        uint8_t first;

        if (!ReadCode(&r, width, &code))
            return RAST_LZW_INPUT_TRUNCATED;

        if (firstPhysicalCode)
        {
            firstPhysicalCode = 0;
            if (code != CLEAR_CODE)
                return RAST_LZW_BAD_FIRST_CODE;
        }

        if (code == CLEAR_CODE)
        {
            width = 9u;
            nextCode = FIRST_CODE;
            haveOld = 0;
            continue;
        }

        if (code == EOI_CODE)
        {
            /*
             * Whole-file shipping streams place EOI in the final physical
             * source byte.  The resident $00:2B29 memory-source path differs:
             * it stops at EOI inside a larger memory window and ignores later
             * bytes.  DecodeCore supports both contracts.
             */
            if (requirePhysicalEof && r.pos != srcSize)
                return RAST_LZW_TRAILING_BYTES;

            *dstSize = outPos;
            if (srcUsed)
                * srcUsed = r.pos;
            return RAST_LZW_OK;
        }

        work = code;

        /* Standard LZW KwKwK special case. */
        if (work >= nextCode)
        {
            if (!haveOld || work != nextCode)
                return RAST_LZW_INVALID_CODE;

            if (sp >= MAX_CODES)
                return RAST_LZW_INVALID_CODE;

            stack[sp++] = oldFirst;
            work = oldCode;
        }

        while (work >= 256u)
        {
            if (work >= nextCode || sp >= MAX_CODES)
                return RAST_LZW_INVALID_CODE;

            stack[sp++] = suffix[work];
            work = prefix[work];
        }

        first = (uint8_t)work;

        if (sp >= MAX_CODES)
            return RAST_LZW_INVALID_CODE;
        stack[sp++] = first;

        while (sp)
        {
            if (outPos >= dstCapacity)
                return RAST_LZW_OUTPUT_FULL;

            dst[outPos++] = stack[--sp];
        }

        if (haveOld && nextCode < MAX_CODES)
        {
            prefix[nextCode] = oldCode;
            suffix[nextCode] = first;
            ++nextCode;

            /* Decoder-side late change. */
            if (nextCode >= (1u << width) && width < 12u)
                ++width;
        }

        oldCode = code;
        oldFirst = first;
        haveOld = 1;
    }
}

RastanLzwStatus Rastan_LzwDecode(
    const uint8_t *src,
    size_t srcSize,
    uint8_t *dst,
    size_t dstCapacity,
    size_t *dstSize)
{
    return DecodeCore(
        src, srcSize, dst, dstCapacity, dstSize, NULL, 1);
}

RastanLzwStatus Rastan_LzwDecodePrefix(
    const uint8_t *src,
    size_t srcSize,
    uint8_t *dst,
    size_t dstCapacity,
    size_t *dstSize,
    size_t *srcUsed)
{
    if (!srcUsed)
        return RAST_LZW_BAD_ARGUMENT;

    return DecodeCore(
        src, srcSize, dst, dstCapacity, dstSize, srcUsed, 0);
}

static uint32_t HashPair(uint16_t prefix, uint8_t suffix)
{
    return (((uint32_t)prefix * 257u) ^ suffix) & (HASH_SIZE - 1u);
}

static void ResetHash(uint16_t *hashCode)
{
    size_t i;
    for (i = 0; i < HASH_SIZE; ++i)
        hashCode[i] = HASH_EMPTY;
}

static int FindPair(
    const uint16_t *hashCode,
    const uint16_t *prefix,
    const uint8_t *suffix,
    uint16_t prefixCode,
    uint8_t suffixByte,
    uint16_t *found)
{
    uint32_t slot = HashPair(prefixCode, suffixByte);
    uint32_t start = slot;

    for (;;)
    {
        uint16_t code = hashCode[slot];

        if (code == HASH_EMPTY)
            return 0;

        if (prefix[code] == prefixCode && suffix[code] == suffixByte)
        {
            *found = code;
            return 1;
        }

        slot = (slot + 1u) & (HASH_SIZE - 1u);
        if (slot == start)
            return 0;
    }
}

static int InsertPair(
    uint16_t *hashCode,
    const uint16_t *prefix,
    const uint8_t *suffix,
    uint16_t code)
{
    uint32_t slot = HashPair(prefix[code], suffix[code]);
    uint32_t start = slot;

    while (hashCode[slot] != HASH_EMPTY)
    {
        slot = (slot + 1u) & (HASH_SIZE - 1u);
        if (slot == start)
            return 0;
    }

    hashCode[slot] = code;
    return 1;
}

RastanLzwStatus Rastan_LzwEncode(
    const uint8_t *src,
    size_t srcSize,
    uint8_t *dst,
    size_t dstCapacity,
    size_t *dstSize)
{
    uint16_t prefix[MAX_CODES];
    uint8_t suffix[MAX_CODES];
    uint16_t hashCode[HASH_SIZE];

    BitWriter w;
    unsigned width = 9u;
    uint16_t nextCode = FIRST_CODE;
    uint16_t current;
    size_t i;

    if (!src || !dst || !dstSize)
        return RAST_LZW_BAD_ARGUMENT;

    memset(&w, 0, sizeof(w));
    w.dst = dst;
    w.capacity = dstCapacity;

    ResetHash(hashCode);

    if (!WriteCode(&w, CLEAR_CODE, width))
        return RAST_LZW_OUTPUT_FULL;

    if (srcSize == 0u)
    {
        if (!WriteCode(&w, EOI_CODE, width) || !FinishWriter(&w))
            return RAST_LZW_OUTPUT_FULL;

        *dstSize = w.pos;
        return RAST_LZW_OK;
    }

    current = src[0];

    for (i = 1; i < srcSize; ++i)
    {
        uint8_t ch = src[i];
        uint16_t found;

        if (FindPair(
            hashCode, prefix, suffix, current, ch, &found))
        {
            current = found;
            continue;
        }

        if (!WriteCode(&w, current, width))
            return RAST_LZW_OUTPUT_FULL;

        if (nextCode < MAX_CODES)
        {
            prefix[nextCode] = current;
            suffix[nextCode] = ch;

            if (!InsertPair(hashCode, prefix, suffix, nextCode))
                return RAST_LZW_INVALID_CODE;

            ++nextCode;

            /*
             * Encoder-side transition is one phrase later than the decoder.
             * This exact '>' condition is required for byte-identical
             * reconstruction of the shipping streams.
             */
            if (nextCode > (1u << width) && width < 12u)
                ++width;
        }
        else
        {
            /*
             * Shipping data clears immediately when a new phrase would be
             * required with a full 4096-entry dictionary.
             */
            if (!WriteCode(&w, CLEAR_CODE, width))
                return RAST_LZW_OUTPUT_FULL;

            ResetHash(hashCode);
            width = 9u;
            nextCode = FIRST_CODE;
        }

        current = ch;
    }

    if (!WriteCode(&w, current, width) ||
       !WriteCode(&w, EOI_CODE, width) ||
       !FinishWriter(&w))
        return RAST_LZW_OUTPUT_FULL;

    *dstSize = w.pos;
    return RAST_LZW_OK;
}
