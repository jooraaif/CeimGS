/*
 CeimGS - Stage runtime interface

 Types and declarations for stage runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_STAGE_RUNTIME_H
#define RASTAN_STAGE_RUNTIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum
{
    RAST_STAGE_PHASE_COUNT = 12,
    RAST_STAGE_MAX_CELLS = 4096,
    RAST_STAGE_MAX_PIXEL_ROWS = 2048
};

#define RAST_STAGE_SET_BASE24       UINT32_C(0x040000)
#define RAST_STAGE_FLG_BASE24       UINT32_C(0x063000)
#define RAST_STAGE_MAP_BASE24       UINT32_C(0x065000)
#define RAST_STAGE_ROW_BASE24       UINT32_C(0xE1A000)
#define RAST_STAGE_OVERLAY_BASE24   UINT32_C(0x02EC00)

/* Raw RASTAN.SYSTEM filename-table byte offsets. */
#define RAST_STAGE_NO_RESOURCE      UINT16_C(0xFFFF)

typedef struct RastanStagePhaseDescriptor
{
    const char *setPath;
    const char *mapPath;
    const char *flgPath;
    uint16_t overlayFilenameOffset;
    uint16_t extraFilenameOffset;
    uint16_t rawExtraDestination;
} RastanStagePhaseDescriptor;

typedef enum RastanStageRuntimeStatus
{
    RAST_STAGE_RUNTIME_OK = 0,
    RAST_STAGE_RUNTIME_BAD_ARGUMENT,
    RAST_STAGE_RUNTIME_BAD_PHASE,
    RAST_STAGE_RUNTIME_BAD_STREAM,
    RAST_STAGE_RUNTIME_DIMENSION_MISMATCH,
    RAST_STAGE_RUNTIME_GRID_TOO_LARGE
} RastanStageRuntimeStatus;

/* MAP and FLG are parallel grids: graphics selection and terrain/encounter
 * metadata remain separate. The row lookup exposes the original byte offset
 * into those word arrays for each vertical pixel, not a graphics row stride. */
typedef struct RastanStageRuntime
{
    uint8_t phase;
    uint16_t widthCells;
    uint16_t heightCells;
    uint16_t widthBytes;
    size_t cellCount;
    size_t rowWordCount;
    uint16_t mapCells[RAST_STAGE_MAX_CELLS];
    uint16_t flgCells[RAST_STAGE_MAX_CELLS];
    uint16_t rowLookup[RAST_STAGE_MAX_PIXEL_ROWS];
} RastanStageRuntime;

const RastanStagePhaseDescriptor *Rastan_StagePhaseDescriptor(
    uint8_t phase);

uint32_t Rastan_StageExtraDestination24(
    const RastanStagePhaseDescriptor *descriptor);

RastanStageRuntimeStatus Rastan_StageRuntimeInitDecoded(
    RastanStageRuntime *runtime,
    uint8_t phase,
    const uint8_t *decodedMap,
    size_t decodedMapSize,
    const uint8_t *decodedFlg,
    size_t decodedFlgSize);

/* Exact terrain/camera callback ABI used by RastanTerrainMemory. */
uint16_t Rastan_StageReadWord24Callback(
    uint32_t address24,
    void *user);

bool Rastan_StageMapCell(
    const RastanStageRuntime *runtime,
    uint16_t xCell,
    uint16_t yCell,
    uint16_t *outWord);

bool Rastan_StageFlgCell(
    const RastanStageRuntime *runtime,
    uint16_t xCell,
    uint16_t yCell,
    uint16_t *outWord);

#endif
