/*
 CeimGS - Shape compilation

 Reconstruct the original shape compilation operations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_shape_compiler.h"

#include <string.h>

static uint16_t read16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint16_t read_word(const uint8_t *p, size_t i)
{
    return (uint16_t)((uint16_t)p[i] | ((uint16_t)p[i + 1u] << 8));
}

static uint32_t bank_of(uint32_t a)
{
    return a & 0xFF0000u;
}

static uint16_t low16_of(uint32_t a)
{
    return (uint16_t)(a & 0xFFFFu);
}

static bool code_put(RastanShapeCodeBuffer *b, uint32_t address, uint8_t v)
{
    uint32_t delta;
    if (b == NULL || b->bytes == NULL || address < b->baseAddress)
        return false;
    delta = address - b->baseAddress;
    if ((size_t)delta >= b->capacity)
        return false;
    b->bytes[delta] = v;
    return true;
}

static bool emit8(RastanShapeCodeBuffer *b, uint32_t *p, uint8_t v)
{
    uint16_t lo;
    if (b == NULL || p == NULL)
        return false;
    lo = low16_of(*p);
    if (!code_put(b, *p, v))
        return false;
    if (lo == 0xFFFFu)
        return false; /* retail relies on explicit JML before implicit wrap */
    *p += 1u;
    return true;
}

static bool emit16(RastanShapeCodeBuffer *b, uint32_t *p, uint16_t v)
{
    return emit8(b, p, (uint8_t)v)
        && emit8(b, p, (uint8_t)(v >> 8));
}

/* The generated program has a 16-bit program counter within each bank.
 * A long jump is needed to continue in the next bank; incrementing a
 * host buffer offset alone would not encode the native control flow. */
static bool maybe_emit_bank_jump(RastanShapeCodeBuffer *b, uint32_t *p)
{
    uint32_t nextBank;
    if (low16_of(*p) < RAST_SHAPE_CODE_WRAP_AT)
        return true;
    if (((*p >> 16) & 0xFFu) == 0xFFu)
        return false;
    nextBank = (bank_of(*p) + 0x010000u) & 0xFFFFFFu;
    if (!emit8(b, p, 0x5Cu)) /* JML $nn:0000 */
        return false;
    if (!emit16(b, p, 0x0000u))
        return false;
    if (!emit8(b, p, (uint8_t)(nextBank >> 16)))
        return false;
    *p = nextBank;
    return true;
}

bool Rastan_ShapeParseHeader(
    const uint8_t *record,
    size_t recordSize,
    RastanShapeHeader *outHeader)
{
    uint16_t packedSize;
    if (record == NULL || outHeader == NULL || recordSize < RAST_SHAPE_HEADER_SIZE)
        return false;
    packedSize = read16(record);
    if ((size_t)packedSize > recordSize - RAST_SHAPE_HEADER_SIZE)
        return false;
    outHeader->packedSize = packedSize;
    outHeader->widthBytes = record[2];
    outHeader->heightLines = record[3];
    outHeader->maskByte = record[4];
    outHeader->drawX = (int8_t)record[5];
    outHeader->drawY = (int8_t)record[6];
    outHeader->flags = record[7];
    /* RNDASHPDATA group $06 / selector $0600 has an all-zero facing record.
     * Retail MAKECODE's zero-row/zero-column loops emit no pixel operations;
     * keep that commercial empty pose executable instead of treating it as a
     * corrupt sprite and stopping the live DCB scheduler. */
    return (outHeader->widthBytes != 0u && outHeader->heightLines != 0u) ||
        (outHeader->widthBytes == 0u && outHeader->heightLines == 0u && packedSize == 0u);
}

static bool unpack_write(
    uint8_t value,
    const RastanShapeHeader *header,
    uint8_t *out,
    size_t cap,
    size_t *y,
    uint8_t *lineRemain)
{
    if (*y >= cap)
        return false;
    out[(*y)++] = value;
    --*lineRemain;
    if (*lineRemain == 0u)
    {
        *lineRemain = header->widthBytes;
        if ((header->widthBytes & 1u) != 0u)
        {
            if (*y >= cap)
                return false;
            out[(*y)++] = header->maskByte;
        }
    }
    return true;
}

bool Rastan_ShapeUnpack(
    const uint8_t *packed,
    size_t packedSize,
    const RastanShapeHeader *header,
    uint8_t *outPixels,
    size_t outCapacity,
    uint16_t *outPaddedWidth,
    uint16_t *outSize)
{
    size_t x = 0u, y = 0u;
    uint8_t lineRemain;
    uint16_t paddedWidth;
    size_t geometrySize;

    if (packed == NULL || header == NULL || outPixels == NULL)
        return false;
    if (packedSize != header->packedSize)
        return false;

    if (header->widthBytes == 0u || header->heightLines == 0u)
    {
        if (header->widthBytes != 0u || header->heightLines != 0u || packedSize != 0u)
            return false;
        if (outPaddedWidth != NULL)
            *outPaddedWidth = 0u;
        if (outSize != NULL)
            *outSize = 0u;
        return true;
    }

    paddedWidth = (uint16_t)header->widthBytes + (uint16_t)(header->widthBytes & 1u);
    geometrySize = (size_t)paddedWidth * header->heightLines;
    if (geometrySize > outCapacity || geometrySize > 0xFFFFu)
        return false;
    lineRemain = header->widthBytes;

    /* Three packed operations: copy from the preceding padded scanline,
     * repeat a byte, or copy literals. This is the shape-specific packing
     * layer, separate from the resource-file LZW decoder. */
    while (x < packedSize)
    {
        uint8_t control = packed[x];
        unsigned count = (unsigned)(control & 0x3Fu);
        if ((control & 0x80u) != 0u)
        {
            unsigned n;
            ++x;
            for (n = 0u; n <= count; ++n)
            {
                size_t back = y - paddedWidth;
                if (y < paddedWidth || back >= y)
                    return false;
                if (!unpack_write(outPixels[back], header, outPixels, outCapacity, &y, &lineRemain))
                    return false;
            }
        }
        else if ((control & 0x40u) != 0u)
        {
            unsigned n;
            uint8_t value;
            ++x;
            if (x >= packedSize)
                return false;
            value = packed[x++];
            for (n = 0u; n < count + 2u; ++n)
            {
                if (!unpack_write(value, header, outPixels, outCapacity, &y, &lineRemain))
                    return false;
            }
        }
        else
        {
            unsigned n;
            ++x;
            for (n = 0u; n <= count; ++n)
            {
                if (x >= packedSize)
                    return false;
                if (!unpack_write(packed[x++], header, outPixels, outCapacity, &y, &lineRemain))
                    return false;
            }
        }
        if (y > outCapacity || y > 0xFFFFu)
            return false;
    }

    /*
     * Retail $ECF6 stops on packed-byte exhaustion, not on declared geometry.
     * Commercial records can expand a few trailing bytes beyond width*height;
     * MAKECODE consumes only the declared geometry while MASKSPRT maps all Y bytes.
     */
    if (outPaddedWidth != NULL)
        *outPaddedWidth = paddedWidth;
    if (outSize != NULL)
        *outSize = (uint16_t)y;
    return true;
}

void Rastan_ShapeMaskStateInit(RastanShapeMaskState *state)
{
    unsigned i;
    if (state == NULL)
        return;
    for (i = 0u; i < 256u; ++i)
    {
        state->pixelTable[i] = (uint8_t)i;
        state->maskTable[i] = 0u;
    }
    state->oldMaskWord = 0xFFFFu;
    state->initialized = true;
}

void Rastan_ShapeMaskStatePrepare(
    RastanShapeMaskState *state,
    uint8_t maskByte)
{
    unsigned i;
    unsigned m;
    unsigned y;
    uint16_t repeated;
    if (state == NULL)
        return;
    if (!state->initialized)
        Rastan_ShapeMaskStateInit(state);
    repeated = (uint16_t)maskByte | ((uint16_t)maskByte << 8);
    if (state->oldMaskWord == repeated)
        return;

    /* Released $03:EB50-$EB63 rebuild identity pixels and zero masks before
     * installing the current key. Old shape keys must not remain transparent. */
    for (i = 0u; i < 256u; ++i)
    {
        state->pixelTable[i] = (uint8_t)i;
        state->maskTable[i] = 0u;
    }
    m = maskByte & 0x0Fu;
    y = m << 4;
    for (i = 0u; i < 256u; i += 16u)
    {
        state->maskTable[i + m] = 0x0Fu;
        state->pixelTable[i + m] = (uint8_t)i;
    }
    for (i = 0u; i < 16u; ++i)
    {
        state->maskTable[y + i] = 0xF0u;
        state->pixelTable[y + i] = (uint8_t)i;
    }
    y |= m;
    state->pixelTable[y] = 0u;
    state->maskTable[y] = 0xFFu;
    /* Retail stores only the low mask nibble at $EDBD. */
    state->oldMaskWord = (uint16_t)m;
}

void Rastan_ShapeBuildMaskTables(
    uint8_t maskByte,
    uint8_t pixelTable[256],
    uint8_t maskTable[256])
{
    RastanShapeMaskState state;
    Rastan_ShapeMaskStateInit(&state);
    Rastan_ShapeMaskStatePrepare(&state, maskByte);
    if (pixelTable != NULL)
        memcpy(pixelTable, state.pixelTable, sizeof(state.pixelTable));
    if (maskTable != NULL)
        memcpy(maskTable, state.maskTable, sizeof(state.maskTable));
}

bool Rastan_ShapeApplyMask(
    const uint8_t *unpacked,
    uint16_t unpackedSize,
    RastanShapeMaskState *maskState,
    uint8_t maskByte,
    uint8_t *outPixels,
    uint8_t *outMasks,
    size_t outCapacity)
{
    uint16_t i;
    if (unpacked == NULL || maskState == NULL || outPixels == NULL
        || outMasks == NULL || unpackedSize > outCapacity)
        return false;
    Rastan_ShapeMaskStatePrepare(maskState, maskByte);
    for (i = 0u; i < unpackedSize; ++i)
    {
        uint8_t v = unpacked[i];
        outPixels[i] = maskState->pixelTable[v];
        outMasks[i] = maskState->maskTable[v];
    }
    return true;
}

int16_t Rastan_ShapeScreenOffset(const RastanShapeHeader *header)
{
    int32_t v;
    if (header == NULL)
        return 0;
    v = (int32_t)header->drawX + (int32_t)header->drawY * RAST_SHAPE_SCANLINE_BYTES;
    return (int16_t)(uint16_t)v;
}

uint32_t Rastan_ShapeTableEntryAddress(
    uint16_t shapeIndex,
    RastanShapeFacing facing)
{
    uint32_t base = facing == RAST_SHAPE_FACING_RIGHT
        ? RAST_SHAPE_RIGHT_TABLE_ADDR
        : RAST_SHAPE_LEFT_TABLE_ADDR;
    return 0x030000u | ((base + (uint32_t)shapeIndex * 4u) & 0xFFFFu);
}

uint32_t Rastan_ShapeGroupBaseEntryAddress(uint8_t group)
{
    return 0x030000u | ((RAST_SHAPE_GROUP_BASE_ADDR + (uint32_t)group * 2u) & 0xFFFFu);
}

void Rastan_ShapeInitTablesReset(
    RastanShapeInitTables *tables,
    uint16_t startingShapeCount)
{
    if (tables == NULL)
        return;
    memset(tables, 0, sizeof(*tables));
    tables->shapeCount = startingShapeCount;
}

bool Rastan_ShapeInitTablesBeginGroup(
    RastanShapeInitTables *tables,
    uint8_t group)
{
    if (tables == NULL || group >= RAST_SHAPE_GROUP_CAPACITY
        || tables->shapeCount >= RAST_SHAPE_TABLE_CAPACITY)
        return false;
    tables->groupBase[group] = tables->shapeCount;
    return true;
}

bool Rastan_ShapeInitTablesPublishFacing(
    RastanShapeInitTables *tables,
    RastanShapeFacing facing,
    bool sourcePresent,
    uint32_t codeAddress)
{
    uint16_t i;
    if (tables == NULL || tables->shapeCount >= RAST_SHAPE_TABLE_CAPACITY)
        return false;
    i = tables->shapeCount;
    if (facing == RAST_SHAPE_FACING_LEFT)
    {
        /* Commercial pair tables never use a zero left pointer. */
        if (!sourcePresent)
            return false;
        tables->leftCode[i] = codeAddress & 0xFFFFFFu;
        tables->leftValid[i] = 1u;
        return true;
    }
    if (facing != RAST_SHAPE_FACING_RIGHT)
        return false;
    if (sourcePresent)
    {
        tables->rightCode[i] = codeAddress & 0xFFFFFFu;
        tables->rightValid[i] = 1u;
        return true;
    }
    /* $E89C..$E8AB: right source pointer zero => copy left table entry. */
    if (tables->leftValid[i] == 0u)
        return false;
    tables->rightCode[i] = tables->leftCode[i];
    tables->rightValid[i] = 1u;
    return true;
}

bool Rastan_ShapeInitTablesAdvancePair(
    RastanShapeInitTables *tables)
{
    if (tables == NULL || tables->shapeCount >= RAST_SHAPE_TABLE_CAPACITY)
        return false;
    if (tables->leftValid[tables->shapeCount] == 0u
        || tables->rightValid[tables->shapeCount] == 0u)
        return false;
    ++tables->shapeCount;
    return tables->shapeCount <= RAST_SHAPE_TABLE_CAPACITY;
}

static bool emit_draw_word(
    RastanShapeCodeBuffer *out,
    uint32_t *p,
    uint8_t dpOffset,
    uint16_t shapeWord,
    uint16_t maskWord,
    bool backsave)
{
    /* Generate a different instruction sequence for transparent, opaque
     * and mixed words. Fully transparent words emit nothing; opaque words
     * avoid the read/modify/write needed by mixed pixels. Backsave adds
     * the original screen word to the threaded restore stack. */
    if (maskWord == 0xFFFFu)
        return true;

    if (maskWord == 0u)
    {
        if (backsave)
        {
            if (!emit8(out, p, 0xD4u) || !emit8(out, p, dpOffset)) /* PEI dp */
                return false;
        }
        if (shapeWord == 0u)
            return emit8(out, p, 0x64u) && emit8(out, p, dpOffset); /* STZ dp */
        return emit8(out, p, 0xA9u) && emit16(out, p, shapeWord)
            && emit8(out, p, 0x85u) && emit8(out, p, dpOffset);
    }

    if (!emit8(out, p, 0xA5u) || !emit8(out, p, dpOffset)) /* LDA dp */
        return false;
    if (backsave && !emit8(out, p, 0x48u)) /* PHA */
        return false;
    if (!emit8(out, p, 0x29u) || !emit16(out, p, maskWord)) /* AND # */
        return false;
    if (shapeWord != 0u)
    {
        if (!emit8(out, p, 0x09u) || !emit16(out, p, shapeWord)) /* ORA # */
            return false;
    }
    return emit8(out, p, 0x85u) && emit8(out, p, dpOffset); /* STA dp */
}

static bool emit_jml_exec_cont(RastanShapeCodeBuffer *out, uint32_t *p)
{
    return emit8(out, p, 0x5Cu)
        && emit8(out, p, 0xBDu)
        && emit8(out, p, 0xECu)
        && emit8(out, p, 0x03u);
}

bool Rastan_ShapeEmitCode(
    const RastanShapeHeader *header,
    const RastanShapeWorkspace *workspace,
    uint32_t codeAddress,
    RastanShapeCodeBuffer *outCode,
    RastanShapeCompileResult *outResult)
{
    uint32_t p = codeAddress & 0xFFFFFFu;
    uint32_t restoreAddress = 0u;
    uint16_t row, col;
    uint16_t width, height;
    uint16_t dpRowOffset = 0u;
    bool backsave;

    if (header == NULL || workspace == NULL || outCode == NULL || outResult == NULL)
        return false;
    width = workspace->paddedWidth;
    height = header->heightLines;
    backsave = (header->flags & RAST_SHAPE_FLAG_BACKSAVE) != 0u;
    if (workspace->pixels == NULL || workspace->masks == NULL ||
        ((width == 0u || height == 0u) &&
         (width != 0u || height != 0u || backsave)))
        return false;
    if ((width & 1u) != 0u || (uint32_t)width * height > workspace->unpackedSize)
        return false;
    if (width > 0x00A0u) /* direct-page second-row scheme assumes dp offset remains byte-sized */
        return false;
    /* ADC #screenOffset ; TCD ; CLC */
    if (!emit8(outCode, &p, 0x69u)
        || !emit16(outCode, &p, (uint16_t)Rastan_ShapeScreenOffset(header))
        || !emit8(outCode, &p, 0x5Bu)
        || !emit8(outCode, &p, 0x18u))
        return false;

    for (row = 0u; row < height; ++row)
    {
        size_t base = (size_t)row * width;
        for (col = 0u; col < width; col += 2u)
        {
            uint16_t shapeWord, maskWord, off;
            if (!maybe_emit_bank_jump(outCode, &p))
                return false;
            shapeWord = read_word(workspace->pixels, base + col);
            maskWord = read_word(workspace->masks, base + col);
            off = (uint16_t)(col + dpRowOffset);
            if (off > 0x00FFu)
                return false;
            if (!emit_draw_word(outCode, &p, (uint8_t)off, shapeWord, maskWord, backsave))
                return false;
        }
        if (row + 1u < height)
        {
            if (dpRowOffset == 0u)
            {
                dpRowOffset = RAST_SHAPE_SCANLINE_BYTES;
            }
            else
            {
                dpRowOffset = 0u;
                if (!emit8(outCode, &p, 0x7Bu) /* TDC */
                    || !emit8(outCode, &p, 0x69u) || !emit16(outCode, &p, RAST_SHAPE_DP_PAIR_BYTES)
                    || !emit8(outCode, &p, 0x5Bu)) /* TCD */
                    return false;
            }
        }
    }

    if (backsave)
    {
        uint16_t peaOperand;
        /* Retail PEA holds restore-entry-1; restore begins after this 5-byte prefix + 4-byte JML. */
        if ((uint32_t)low16_of(p) + 9u > 0x10000u)
            return false;
        peaOperand = (uint16_t)(low16_of(p) + 8u);
        if (!emit8(outCode, &p, 0x0Bu) /* PHD */
            || !emit8(outCode, &p, 0x4Bu) /* PHK */
            || !emit8(outCode, &p, 0xF4u) /* PEA */
            || !emit16(outCode, &p, peaOperand))
            return false;
    }
    if (!emit_jml_exec_cont(outCode, &p))
        return false;

    if (backsave)
    {
        uint16_t reverseDpOffset = ((height & 1u) == 0u) ? RAST_SHAPE_SCANLINE_BYTES : 0u;
        restoreAddress = p;
        /* CLC; PLA; ADC $02:2A31; TCD; SEC */
        if (!emit8(outCode, &p, 0x18u) || !emit8(outCode, &p, 0x68u)
            || !emit8(outCode, &p, 0x6Fu)
            || !emit8(outCode, &p, 0x31u) || !emit8(outCode, &p, 0x2Au) || !emit8(outCode, &p, 0x02u)
            || !emit8(outCode, &p, 0x5Bu) || !emit8(outCode, &p, 0x38u))
            return false;

        for (row = height; row-- > 0u;)
        {
            size_t base = (size_t)row * width;
            for (col = width; col != 0u;)
            {
                uint16_t maskWord, off;
                col = (uint16_t)(col - 2u);
                if (!maybe_emit_bank_jump(outCode, &p))
                    return false;
                maskWord = read_word(workspace->masks, base + col);
                if (maskWord == 0xFFFFu)
                    continue;
                off = (uint16_t)(col + reverseDpOffset);
                if (off > 0x00FFu)
                    return false;
                /* PLX ; STX dp */
                if (!emit8(outCode, &p, 0xFAu)
                    || !emit8(outCode, &p, 0x86u)
                    || !emit8(outCode, &p, (uint8_t)off))
                    return false;
            }
            if (row != 0u)
            {
                if (reverseDpOffset != 0u)
                {
                    reverseDpOffset = 0u;
                }
                else
                {
                    reverseDpOffset = RAST_SHAPE_SCANLINE_BYTES;
                    /* SBC #$0140 ; TCD */
                    if (!emit8(outCode, &p, 0xE9u)
                        || !emit16(outCode, &p, RAST_SHAPE_DP_PAIR_BYTES)
                        || !emit8(outCode, &p, 0x5Bu))
                        return false;
                }
            }
        }
        if (!emit8(outCode, &p, 0x6Bu)) /* RTL */
            return false;
    }

    outResult->codeAddress = codeAddress & 0xFFFFFFu;
    outResult->nextCodeAddress = p;
    outResult->restoreAddress = restoreAddress;
    outResult->paddedWidth = width;
    outResult->unpackedSize = workspace->unpackedSize;
    outResult->screenOffset = Rastan_ShapeScreenOffset(header);
    outResult->hasRestore = backsave;
    return true;
}

bool Rastan_ShapeCompileRecord(
    const uint8_t *record,
    size_t recordSize,
    uint32_t codeAddress,
    RastanShapeMaskState *maskState,
    RastanShapeWorkspace *workspace,
    RastanShapeCodeBuffer *outCode,
    RastanShapeCompileResult *outResult)
{
    RastanShapeHeader h;
    uint16_t paddedWidth, unpackedSize;
    if (maskState == NULL || workspace == NULL || workspace->pixels == NULL || workspace->masks == NULL)
        return false;
    if (!Rastan_ShapeParseHeader(record, recordSize, &h))
        return false;
    /*
     * $ECF6 stops when the record's packed-byte count is exhausted, while
     * $E950 MAKECODE reads the full declared rectangle.  One shipping phase-0
     * record ($04:8342, selector $060C) expands to fewer bytes than that
     * rectangle.  Start this host scratch rectangle transparent so the
     * unwritten tail is deterministic; this avoids reading uninitialized host
     * memory, but the Apple IIgs scratch-buffer contents for that malformed
     * record remain unresolved.
     */
    {
        size_t geometry = (size_t)(h.widthBytes + (h.widthBytes & 1u))
            * h.heightLines;
        if (geometry > workspace->capacity)
            return false;
        memset(workspace->pixels, 0, geometry);
    }
    /* Unpack into pixels first; masks is temporary scratch for transformed pixels. */
    if (!Rastan_ShapeUnpack(
            record + RAST_SHAPE_HEADER_SIZE,
            h.packedSize,
            &h,
            workspace->pixels,
            workspace->capacity,
            &paddedWidth,
            &unpackedSize))
        return false;
    if ((size_t)paddedWidth * h.heightLines > unpackedSize)
        unpackedSize = (uint16_t)(paddedWidth * h.heightLines);
    if (!Rastan_ShapeApplyMask(
            workspace->pixels,
            unpackedSize,
            maskState,
            h.maskByte,
            workspace->masks,
            workspace->pixels,
            workspace->capacity))
        return false;
    /* ApplyMask above writes mapped pixels to masks and mapped masks to pixels; swap in-place. */
    {
        uint8_t *tmp = workspace->pixels;
        workspace->pixels = workspace->masks;
        workspace->masks = tmp;
    }
    workspace->paddedWidth = paddedWidth;
    workspace->unpackedSize = unpackedSize;
    return Rastan_ShapeEmitCode(&h, workspace, codeAddress, outCode, outResult);
}

