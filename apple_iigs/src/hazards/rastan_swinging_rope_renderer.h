/*
 CeimGS - Swinging rope rendering interface

 Types and declarations for swinging rope rendering.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SWINGING_ROPE_RENDERER_H
#define RASTAN_SWINGING_ROPE_RENDERER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../rendering/rastan_restore_stack.h"
#include "../rendering/rastan_shape_executor.h"

enum
{
    RAST_ROPE_RENDERER_LONG = 0x039A69u,
    RAST_ROPE_RESTORE_LONG = 0x039B4Cu,
    RAST_ROPE_PATTERN_ADDR = 0x9B87u,
    RAST_ROPE_MASK_ADDR = 0x9C07u,
    RAST_ROPE_POINTER_ADDR = 0x9C87u,
    RAST_ROPE_PROFILE_ADDR = 0x9CE9u,
    RAST_ROPE_PROFILE_END_EXCLUSIVE = 0xBD75u,
    RAST_ROPE_PHASE_COUNT = 48u,
    RAST_ROPE_SELECTOR_MAX = 0x005Eu
};

typedef enum RastanSwingingRopeRenderStatus
{
    RAST_ROPE_RENDER_OK = 0,
    RAST_ROPE_RENDER_REJECTED,
    RAST_ROPE_RENDER_BAD_ARGUMENT,
    RAST_ROPE_RENDER_BAD_SELECTOR,
    RAST_ROPE_RENDER_BAD_TABLE,
    RAST_ROPE_RENDER_BAD_CHAIN
} RastanSwingingRopeRenderStatus;

typedef struct RastanSwingingRopeRenderResult
{
    bool rendered;
    uint16_t callerCpuSp;
    uint16_t threadStartSp;
    uint16_t threadEndSp;
    uint16_t selectorEven;
    uint16_t clipBytes;
    uint16_t visibleProfileBytes;
    uint16_t profileOperandBase;
    uint16_t topDp;
    uint16_t bottomDp;
    uint32_t screenWriteCount;
    uint32_t savedWordCount;
} RastanSwingingRopeRenderResult;

typedef struct RastanSwingingRopeRestoreOneResult
{
    uint16_t threadStartSp;
    uint16_t threadEndSp;
    uint32_t landingAddress;
    uint32_t nextLandingAddress;
    uint16_t profileOperandBase;
    uint16_t visibleProfileBytes;
    uint32_t restoredWordCount;
} RastanSwingingRopeRestoreOneResult;

typedef struct RastanRestoreMixedResult
{
    uint16_t callerCpuSp;
    uint16_t threadStartSp;
    uint16_t resetRestoreSp;
    uint32_t restoreRecordCount;
    uint32_t ropeRecordCount;
    uint32_t generatedRecordCount;
    uint32_t restoredWordCount;
} RastanRestoreMixedResult;

/*
 * Portable $03:9A69. bank03 is the decoded retail RASTAN2 bank-$03 image,
 * addressed by its 16-bit bank offset. screenX/screenY preserve the raw
 * register values supplied by the $52 scheduler.
 */
RastanSwingingRopeRenderStatus Rastan_SwingingRopeRender(
    const uint8_t *bank03,
    size_t bank03Size,
    uint16_t selectorEven,
    uint16_t screenX,
    uint16_t screenY,
    uint16_t rawScreenOffset2A31,
    uint16_t callerCpuSp,
    RastanRestoreStackState *restoreState,
    RastanShapeExecMemory *memory,
    RastanSwingingRopeRenderResult *resultOut);

/* Execute one $03:9B4C record after its three-byte RTL tuple was consumed. */
RastanSwingingRopeRenderStatus Rastan_SwingingRopeRestoreOne(
    const uint8_t *bank03,
    size_t bank03Size,
    uint16_t rawScreenOffset2A31,
    uint16_t threadSpAfterLanding,
    RastanShapeExecMemory *memory,
    RastanSwingingRopeRestoreOneResult *resultOut);

/*
 * Complete Pass52 shared drain for the two whole-image-proven producer
 * families: custom rope records and Pass53 generated restore records.
 */
RastanSwingingRopeRenderStatus Rastan_RestorePortableMixed(
    const uint8_t *bank03,
    size_t bank03Size,
    const RastanShapeCodeBuffer *generatedCode,
    uint16_t rawScreenOffset2A31,
    uint16_t callerCpuSp,
    RastanRestoreStackState *restoreState,
    RastanShapeExecMemory *memory,
    RastanRestoreMixedResult *resultOut);

#endif
