/*
 CeimGS - Shape construction interface

 Types and declarations for shape construction.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SHAPE_BUILD_H
#define RASTAN_SHAPE_BUILD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rastan_shape_compiler.h"

enum
{
    RAST_SHAPE_BUILD_TOP_COUNT = 12,
    RAST_SHAPE_BUILD_LOAD_BASE = 0x00040000u
};

typedef enum RastanShapeBuildStatus
{
    RAST_SHAPE_BUILD_OK = 0,
    RAST_SHAPE_BUILD_BAD_ARGUMENT,
    RAST_SHAPE_BUILD_BAD_DIRECTORY,
    RAST_SHAPE_BUILD_BAD_POINTER,
    RAST_SHAPE_BUILD_BAD_RECORD,
    RAST_SHAPE_BUILD_COMPILE_FAILED,
    RAST_SHAPE_BUILD_TABLE_FAILED
} RastanShapeBuildStatus;

typedef struct RastanShapeBuildResult
{
    uint16_t startingShapeCount;
    uint16_t finalShapeCount;
    uint32_t startingCodeAddress;
    uint32_t finalCodeAddress;
    uint32_t compiledRecordCount;
    uint32_t rightAliasCount;
    uint32_t groupCount;
} RastanShapeBuildResult;

/*
 * Commercial $02:3297 / $03:E892 container owner.
 *
 * The decoded resident RASTSHPDATA image and raw RND*SHPDATA containers share
 * the same 12-word top-level directory.  A selected top entry points at a
 * sequence of (group id, pointer-table offset) pairs terminated by $FFFF.
 * Each pointer table is consumed as left/right u32 source-pointer pairs.  A
 * zero right pointer aliases the already-compiled left program.  Non-zero
 * source pointers are absolute addresses relative to loadBase (commercially
 * $04:0000) and target the compact Pass53 shape record.
 *
 * This function intentionally DOES NOT reset tables or maskState.  Retail
 * layers resident and round-specific builds into one cumulative shape-count,
 * group-base and mask state.  Callers choose the starting state explicitly.
 */
RastanShapeBuildStatus Rastan_ShapeBuildTop(
    const uint8_t *container,
    size_t containerSize,
    uint8_t topIndex,
    uint32_t loadBase,
    uint32_t *codeAddress,
    RastanShapeMaskState *maskState,
    RastanShapeWorkspace *workspace,
    RastanShapeCodeBuffer *code,
    RastanShapeInitTables *tables,
    RastanShapeBuildResult *resultOut);

#endif
