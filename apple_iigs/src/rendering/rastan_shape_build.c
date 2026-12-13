/*
 CeimGS - Shape construction

 Prepare native shape data for the reconstructed rendering pipeline.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_shape_build.h"

#include <stddef.h>
#include <string.h>

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)rd16(p) | ((uint32_t)rd16(p + 2) << 16);
}

static bool ptr_pair_terminated(uint32_t left, uint32_t right)
{
    /* Retail source tables use $FFFFFFFF; the shipping validator also treats
     * either $FFFF bank word as the terminal pair boundary. */
    return (left >> 16) == 0xFFFFu || (right >> 16) == 0xFFFFu;
}

static RastanShapeBuildStatus compile_source(
    const uint8_t *container,
    size_t containerSize,
    uint32_t loadBase,
    uint32_t sourcePointer,
    uint32_t *codeAddress,
    RastanShapeMaskState *maskState,
    RastanShapeWorkspace *workspace,
    RastanShapeCodeBuffer *code,
    uint32_t *compiledAddress)
{
    uint32_t off;
    uint16_t packedSize;
    RastanShapeCompileResult compiled;

    if (sourcePointer < loadBase)
        return RAST_SHAPE_BUILD_BAD_POINTER;
    off = sourcePointer - loadBase;
    if ((uint64_t)off + RAST_SHAPE_HEADER_SIZE > containerSize)
        return RAST_SHAPE_BUILD_BAD_POINTER;

    packedSize = rd16(container + off);
    if ((uint64_t)off + RAST_SHAPE_HEADER_SIZE + packedSize > containerSize)
        return RAST_SHAPE_BUILD_BAD_RECORD;

    *compiledAddress = *codeAddress;
    if (!Rastan_ShapeCompileRecord(
            container + off,
            (size_t)RAST_SHAPE_HEADER_SIZE + packedSize,
            *codeAddress,
            maskState,
            workspace,
            code,
            &compiled)) {
        return RAST_SHAPE_BUILD_COMPILE_FAILED;
    }
    *codeAddress = compiled.nextCodeAddress;
    return RAST_SHAPE_BUILD_OK;
}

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
    RastanShapeBuildResult *resultOut)
{
    RastanShapeBuildResult result;
    uint32_t groupPos;

    memset(&result, 0, sizeof(result));
    if (container == NULL || codeAddress == NULL || maskState == NULL ||
        workspace == NULL || code == NULL || tables == NULL ||
        topIndex >= RAST_SHAPE_BUILD_TOP_COUNT ||
        containerSize < RAST_SHAPE_BUILD_TOP_COUNT * 2u) {
        return RAST_SHAPE_BUILD_BAD_ARGUMENT;
    }

    result.startingShapeCount = tables->shapeCount;
    result.startingCodeAddress = *codeAddress;
    groupPos = rd16(container + (size_t)topIndex * 2u);
    if (groupPos == 0u || (uint64_t)groupPos + 2u > containerSize)
        return RAST_SHAPE_BUILD_BAD_DIRECTORY;

    for (;;)
    {
        uint16_t groupId;
        uint16_t pointerTableOffset;
        uint32_t q;

        if ((uint64_t)groupPos + 2u > containerSize)
            return RAST_SHAPE_BUILD_BAD_DIRECTORY;
        groupId = rd16(container + groupPos);
        if (groupId == 0xFFFFu)
            break;
        if ((uint64_t)groupPos + 4u > containerSize)
            return RAST_SHAPE_BUILD_BAD_DIRECTORY;
        pointerTableOffset = rd16(container + groupPos + 2u);
        groupPos += 4u;

        if (groupId >= RAST_SHAPE_GROUP_CAPACITY ||
            pointerTableOffset == 0u ||
            (uint64_t)pointerTableOffset + 8u > containerSize) {
            return RAST_SHAPE_BUILD_BAD_DIRECTORY;
        }
        if (!Rastan_ShapeInitTablesBeginGroup(tables, (uint8_t)groupId))
            return RAST_SHAPE_BUILD_TABLE_FAILED;
        ++result.groupCount;

        q = pointerTableOffset;
        for (;;)
        {
            uint32_t left;
            uint32_t right;
            uint32_t start;
            RastanShapeBuildStatus status;

            if ((uint64_t)q + 8u > containerSize)
                return RAST_SHAPE_BUILD_BAD_DIRECTORY;
            left = rd32(container + q);
            right = rd32(container + q + 4u);
            if (ptr_pair_terminated(left, right))
                break;
            if (left == 0u)
                return RAST_SHAPE_BUILD_BAD_POINTER;

            status = compile_source(container, containerSize, loadBase, left,
                                    codeAddress, maskState, workspace, code, &start);
            if (status != RAST_SHAPE_BUILD_OK)
                return status;
            if (!Rastan_ShapeInitTablesPublishFacing(
                    tables, RAST_SHAPE_FACING_LEFT, true, start)) {
                return RAST_SHAPE_BUILD_TABLE_FAILED;
            }
            ++result.compiledRecordCount;

            if (right == 0u)
            {
                if (!Rastan_ShapeInitTablesPublishFacing(
                        tables, RAST_SHAPE_FACING_RIGHT, false, 0u)) {
                    return RAST_SHAPE_BUILD_TABLE_FAILED;
                }
                ++result.rightAliasCount;
            }
            else
            {
                status = compile_source(container, containerSize, loadBase, right,
                                        codeAddress, maskState, workspace, code, &start);
                if (status != RAST_SHAPE_BUILD_OK)
                    return status;
                if (!Rastan_ShapeInitTablesPublishFacing(
                        tables, RAST_SHAPE_FACING_RIGHT, true, start)) {
                    return RAST_SHAPE_BUILD_TABLE_FAILED;
                }
                ++result.compiledRecordCount;
            }

            if (!Rastan_ShapeInitTablesAdvancePair(tables))
                return RAST_SHAPE_BUILD_TABLE_FAILED;
            q += 8u;
        }
    }

    result.finalShapeCount = tables->shapeCount;
    result.finalCodeAddress = *codeAddress;
    if (resultOut != NULL)
        *resultOut = result;
    return RAST_SHAPE_BUILD_OK;
}
