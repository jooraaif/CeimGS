/*
 CeimGS - Shape compilation interface

 Types and declarations for shape compilation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SHAPE_COMPILER_H
#define RASTAN_SHAPE_COMPILER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Shipping RASTAN2 retail compiler / helper addresses. */
enum
{
    RAST_SHAPE_INIT_ADDR       = 0xE892,
    RAST_SHAPE_MASK_ADDR       = 0xEB46,
    RAST_SHAPE_UNPACK_ADDR     = 0xECF6,
    RAST_SHAPE_EXEC_ADDR       = 0xEC96,
    RAST_SHAPE_EXEC_CONT_ADDR  = 0xECBD,
    RAST_SHAPE_COUNT_ADDR      = 0xEFBF,
    RAST_SHAPE_LEFT_TABLE_ADDR = 0xEFC1,
    RAST_SHAPE_RIGHT_TABLE_ADDR = 0xF793,
    RAST_SHAPE_GROUP_BASE_ADDR = 0xFF63,
    RAST_SHAPE_MASK_CACHE_ADDR = 0xEDBD,
    RAST_SHAPE_MASK_TABLE_ADDR = 0xEDBF,
    RAST_SHAPE_PIXEL_TABLE_ADDR = 0xEEBF,
    RAST_SHAPE_HEADER_SIZE     = 8,
    RAST_SHAPE_CODE_WRAP_AT    = 0xFFF0,
    RAST_SHAPE_SCANLINE_BYTES  = 0x00A0,
    RAST_SHAPE_DP_PAIR_BYTES   = 0x0140,
    /* $F793..$FF62 holds exactly 500 four-byte right-facing entries. */
    RAST_SHAPE_TABLE_CAPACITY  = 500,
    RAST_SHAPE_GROUP_CAPACITY  = 128
};

enum
{
    RAST_SHAPE_FLAG_SHIFT    = 0x20,
    RAST_SHAPE_FLAG_REVERSE  = 0x40,
    RAST_SHAPE_FLAG_BACKSAVE = 0x80
};

typedef enum RastanShapeFacing
{
    RAST_SHAPE_FACING_LEFT  = 0x0000,
    RAST_SHAPE_FACING_RIGHT = 0x8000
} RastanShapeFacing;

typedef struct RastanShapeHeader
{
    uint16_t packedSize;
    uint8_t widthBytes;
    uint8_t heightLines;
    uint8_t maskByte;
    int8_t drawX;
    int8_t drawY;
    uint8_t flags;
} RastanShapeHeader;

typedef struct RastanShapeMaskState
{
    uint8_t pixelTable[256];
    uint8_t maskTable[256];
    uint16_t oldMaskWord;
    bool initialized;
} RastanShapeMaskState;

typedef struct RastanShapeWorkspace
{
    uint8_t *pixels;
    uint8_t *masks;
    size_t capacity;
    uint16_t paddedWidth;
    uint16_t unpackedSize;
} RastanShapeWorkspace;

typedef struct RastanShapeCodeBuffer
{
    uint8_t *bytes;
    size_t capacity;
    uint32_t baseAddress;
} RastanShapeCodeBuffer;


typedef struct RastanShapeInitTables
{
    uint16_t shapeCount;
    uint16_t groupBase[RAST_SHAPE_GROUP_CAPACITY];
    uint32_t leftCode[RAST_SHAPE_TABLE_CAPACITY];
    uint32_t rightCode[RAST_SHAPE_TABLE_CAPACITY];
    uint8_t leftValid[RAST_SHAPE_TABLE_CAPACITY];
    uint8_t rightValid[RAST_SHAPE_TABLE_CAPACITY];
} RastanShapeInitTables;

typedef struct RastanShapeCompileResult
{
    uint32_t codeAddress;
    uint32_t nextCodeAddress;
    uint32_t restoreAddress;
    uint16_t paddedWidth;
    uint16_t unpackedSize;
    int16_t screenOffset;
    bool hasRestore;
} RastanShapeCompileResult;

/* Retail compact record parser: packed pixels begin at byte 8. */
bool Rastan_ShapeParseHeader(
    const uint8_t *record,
    size_t recordSize,
    RastanShapeHeader *outHeader);

/*
 * Exact $03:ECF6 packed-sprite expansion, including odd-width mask padding.
 * Retail consumes the complete packed stream; outSize can exceed the declared
 * paddedWidth*height geometry by trailing expanded bytes present in shipping data.
 */
bool Rastan_ShapeUnpack(
    const uint8_t *packed,
    size_t packedSize,
    const RastanShapeHeader *header,
    uint8_t *outPixels,
    size_t outCapacity,
    uint16_t *outPaddedWidth,
    uint16_t *outSize);

/*
 * Exact $03:EB46 stateful mask tables. Retail starts pixelTable as identity,
 * maskTable as zero, and accumulates nibble-mask edits across compiled shapes.
 */
void Rastan_ShapeMaskStateInit(RastanShapeMaskState *state);
void Rastan_ShapeMaskStatePrepare(
    RastanShapeMaskState *state,
    uint8_t maskByte);

/* Pristine one-mask convenience; sequential retail compilation should use state above. */
void Rastan_ShapeBuildMaskTables(
    uint8_t maskByte,
    uint8_t pixelTable[256],
    uint8_t maskTable[256]);

bool Rastan_ShapeApplyMask(
    const uint8_t *unpacked,
    uint16_t unpackedSize,
    RastanShapeMaskState *maskState,
    uint8_t maskByte,
    uint8_t *outPixels,
    uint8_t *outMasks,
    size_t outCapacity);

/* signed drawX + signed drawY * 160, matching the retail scanline-table result. */
int16_t Rastan_ShapeScreenOffset(const RastanShapeHeader *header);

/* Runtime address-table locations consumed by $03:EC96. */
uint32_t Rastan_ShapeTableEntryAddress(
    uint16_t shapeIndex,
    RastanShapeFacing facing);
uint32_t Rastan_ShapeGroupBaseEntryAddress(uint8_t group);

/*
 * Exact $02:3297 + $03:E892 runtime table orchestration.  One semantic shape
 * consumes one table index containing a required left record and either a
 * compiled right record or the retail zero-pointer alias of the left code.
 */
void Rastan_ShapeInitTablesReset(
    RastanShapeInitTables *tables,
    uint16_t startingShapeCount);
bool Rastan_ShapeInitTablesBeginGroup(
    RastanShapeInitTables *tables,
    uint8_t group);
bool Rastan_ShapeInitTablesPublishFacing(
    RastanShapeInitTables *tables,
    RastanShapeFacing facing,
    bool sourcePresent,
    uint32_t codeAddress);
bool Rastan_ShapeInitTablesAdvancePair(
    RastanShapeInitTables *tables);

/*
 * Exact retail MAKECODE/INITRSTR instruction-stream model from $03:E950..$EB45.
 * Pass146 rastan_final_shape_executor.* executes this emitted language portably.
 * The workspace must already contain masked pixel/mask bytes. Generated code is
 * written at 24-bit codeAddress into outCode. Host safety rejects implicit
 * 16-bit-address wrap; retail inserts explicit JML boundaries at >= $FFF0.
 */
bool Rastan_ShapeEmitCode(
    const RastanShapeHeader *header,
    const RastanShapeWorkspace *workspace,
    uint32_t codeAddress,
    RastanShapeCodeBuffer *outCode,
    RastanShapeCompileResult *outResult);

/* End-to-end one-record retail frontend + emitter. */
bool Rastan_ShapeCompileRecord(
    const uint8_t *record,
    size_t recordSize,
    uint32_t codeAddress,
    RastanShapeMaskState *maskState,
    RastanShapeWorkspace *workspace,
    RastanShapeCodeBuffer *outCode,
    RastanShapeCompileResult *outResult);

#endif
