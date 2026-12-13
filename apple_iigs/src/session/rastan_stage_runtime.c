/*
 CeimGS - Stage runtime

 Reconstruct native stage resource preparation and runtime initialization.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_stage_runtime.h"

#include <string.h>

/* Phase progression and resource identity are separate. Several fortress
 * and boss phases share MAP/FLG/SET files, but load different overlays.
 * Do not assume a new phase always needs a different terrain map. */
static const RastanStagePhaseDescriptor kStagePhases[RAST_STAGE_PHASE_COUNT] = {
    {"MAPS/RND1A.SET", "MAPS/RND1A.MAP", "MAPS/RND1A.FLG", 0xFFFFu, 0xFFFFu, 0xFFFFu},
    {"MAPS/RND1C.SET", "MAPS/RND1C.MAP", "MAPS/RND1C.FLG", 0x0078u, 0xFFFFu, 0xFFFFu},
    {"MAPS/RND1C.SET", "MAPS/RND1C.MAP", "MAPS/RND1C.FLG", 0x007Cu, 0xFFFFu, 0xFFFFu},
    {"MAPS/RND2A.SET", "MAPS/RND2A.MAP", "MAPS/RND2A.FLG", 0x007Au, 0xFFFFu, 0xFFFFu},
    {"MAPS/RND2C.SET", "MAPS/RND2C.MAP", "MAPS/RND2C.FLG", 0x0078u, 0xFFFFu, 0xFFFFu},
    {"MAPS/RND2C.SET", "MAPS/RND2C.MAP", "MAPS/RND2C.FLG", 0x007Eu, 0xFFFFu, 0xFFFFu},
    {"MAPS/RND3A.SET", "MAPS/RND3A.MAP", "MAPS/RND3A.FLG", 0x007Au, 0xFFFFu, 0xFFFFu},
    {"MAPS/RND3C.SET", "MAPS/RND3C.MAP", "MAPS/RND3C.FLG", 0x0078u, 0xFFFFu, 0xFFFFu},
    {"MAPS/RND3C.SET", "MAPS/RND3C.MAP", "MAPS/RND3C.FLG", 0x0080u, 0xFFFFu, 0xFFFFu},
    {"MAPS/RND4A.SET", "MAPS/RND4A.MAP", "MAPS/RND4A.FLG", 0x007Au, 0x0068u, 0x0540u},
    {"MAPS/RND4B.SET", "MAPS/RND4B.MAP", "MAPS/RND4B.FLG", 0x0078u, 0xFFFFu, 0xFFFFu},
    {"MAPS/RND4C.SET", "MAPS/RND4C.MAP", "MAPS/RND4C.FLG", 0x0082u, 0x006Au, 0x0500u}
};

static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static bool parse_grid(
    const uint8_t *decoded,
    size_t decodedSize,
    uint16_t *width,
    uint16_t *height,
    size_t *cellCount)
{
    size_t count;
    size_t expected;

    if (decoded == NULL || decodedSize < 4u)
    {
        return false;
    }

    *width = read_le16(decoded + 0u);
    *height = read_le16(decoded + 2u);
    if (*width == 0u || *height == 0u)
    {
        return false;
    }

    count = (size_t)(*width) * (size_t)(*height);
    if (count > RAST_STAGE_MAX_CELLS)
    {
        return false;
    }

    expected = 4u + count * 2u;
    if (decodedSize != expected)
    {
        return false;
    }

    *cellCount = count;
    return true;
}

static void copy_words(uint16_t *dst, const uint8_t *src, size_t wordCount)
{
    size_t i;
    for (i = 0u; i < wordCount; ++i)
    {
        dst[i] = read_le16(src + i * 2u);
    }
}

const RastanStagePhaseDescriptor *Rastan_StagePhaseDescriptor(
    uint8_t phase)
{
    if (phase >= RAST_STAGE_PHASE_COUNT)
    {
        return NULL;
    }
    return &kStagePhases[phase];
}

uint32_t Rastan_StageExtraDestination24(
    const RastanStagePhaseDescriptor *descriptor)
{
    if (descriptor == NULL || descriptor->rawExtraDestination == RAST_STAGE_NO_RESOURCE)
    {
        return 0u;
    }
    return (uint32_t)descriptor->rawExtraDestination << 8;
}

RastanStageRuntimeStatus Rastan_StageRuntimeInitDecoded(
    RastanStageRuntime *runtime,
    uint8_t phase,
    const uint8_t *decodedMap,
    size_t decodedMapSize,
    const uint8_t *decodedFlg,
    size_t decodedFlgSize)
{
    uint16_t mapW;
    uint16_t mapH;
    uint16_t flgW;
    uint16_t flgH;
    size_t mapCount;
    size_t flgCount;
    size_t rowCount;
    size_t y;

    if (runtime == NULL || decodedMap == NULL || decodedFlg == NULL)
    {
        return RAST_STAGE_RUNTIME_BAD_ARGUMENT;
    }
    if (phase >= RAST_STAGE_PHASE_COUNT)
    {
        return RAST_STAGE_RUNTIME_BAD_PHASE;
    }

    if (!parse_grid(decodedMap, decodedMapSize, &mapW, &mapH, &mapCount) ||
        !parse_grid(decodedFlg, decodedFlgSize, &flgW, &flgH, &flgCount)) {
        return RAST_STAGE_RUNTIME_BAD_STREAM;
    }
    if (mapW != flgW || mapH != flgH || mapCount != flgCount)
    {
        return RAST_STAGE_RUNTIME_DIMENSION_MISMATCH;
    }

    rowCount = (size_t)mapH * 32u;
    if (rowCount > RAST_STAGE_MAX_PIXEL_ROWS || mapCount > RAST_STAGE_MAX_CELLS)
    {
        return RAST_STAGE_RUNTIME_GRID_TOO_LARGE;
    }

    memset(runtime, 0, sizeof(*runtime));
    runtime->phase = phase;
    runtime->widthCells = mapW;
    runtime->heightCells = mapH;
    runtime->widthBytes = (uint16_t)(mapW * 2u);
    runtime->cellCount = mapCount;
    runtime->rowWordCount = rowCount;

    copy_words(runtime->mapCells, decodedMap + 4u, mapCount);
    copy_words(runtime->flgCells, decodedFlg + 4u, flgCount);

    /* Native terrain lookups index this table by pixel Y. Each run of
     * 32 pixels addresses the same row of 16-bit cells. widthBytes is
     * the logical MAP/FLG row stride, not the width of the SHR screen. */
    for (y = 0u; y < rowCount; ++y)
    {
        runtime->rowLookup[y] = (uint16_t)((y / 32u) * (size_t)runtime->widthBytes);
    }

    return RAST_STAGE_RUNTIME_OK;
}

static bool word_window_byte(
    const uint16_t *words,
    size_t wordCount,
    uint32_t byteOffset,
    uint8_t *outByte)
{
    size_t byteCount = wordCount * 2u;
    size_t index;
    uint16_t w;

    if ((size_t)byteOffset >= byteCount || outByte == NULL)
    {
        return false;
    }

    index = (size_t)byteOffset >> 1;
    w = words[index];
    *outByte = ((byteOffset & 1u) == 0u) ? (uint8_t)(w & 0xFFu) : (uint8_t)(w >> 8);
    return true;
}

static bool runtime_byte(
    const RastanStageRuntime *runtime,
    uint32_t address24,
    uint8_t *outByte)
{
    if (runtime == NULL || outByte == NULL)
    {
        return false;
    }

    if (address24 >= RAST_STAGE_FLG_BASE24)
    {
        uint32_t off = address24 - RAST_STAGE_FLG_BASE24;
        if (word_window_byte(runtime->flgCells, runtime->cellCount, off, outByte))
        {
            return true;
        }
    }
    if (address24 >= RAST_STAGE_MAP_BASE24)
    {
        uint32_t off = address24 - RAST_STAGE_MAP_BASE24;
        if (word_window_byte(runtime->mapCells, runtime->cellCount, off, outByte))
        {
            return true;
        }
    }
    if (address24 >= RAST_STAGE_ROW_BASE24)
    {
        uint32_t off = address24 - RAST_STAGE_ROW_BASE24;
        if (word_window_byte(runtime->rowLookup, runtime->rowWordCount, off, outByte))
        {
            return true;
        }
    }

    return false;
}

uint16_t Rastan_StageReadWord24Callback(
    uint32_t address24,
    void *user)
{
    const RastanStageRuntime *runtime = (const RastanStageRuntime *)user;
    uint8_t lo;
    uint8_t hi;

    address24 &= UINT32_C(0x00FFFFFF);
    if (!runtime_byte(runtime, address24, &lo) ||
        !runtime_byte(runtime, (address24 + 1u) & UINT32_C(0x00FFFFFF), &hi)) {
        return 0u;
    }
    return (uint16_t)((uint16_t)lo | ((uint16_t)hi << 8));
}

static bool cell_at(
    const uint16_t *cells,
    const RastanStageRuntime *runtime,
    uint16_t xCell,
    uint16_t yCell,
    uint16_t *outWord)
{
    size_t index;
    if (cells == NULL || runtime == NULL || outWord == NULL ||
        xCell >= runtime->widthCells || yCell >= runtime->heightCells) {
        return false;
    }
    index = (size_t)yCell * (size_t)runtime->widthCells + (size_t)xCell;
    *outWord = cells[index];
    return true;
}

bool Rastan_StageMapCell(
    const RastanStageRuntime *runtime,
    uint16_t xCell,
    uint16_t yCell,
    uint16_t *outWord)
{
    return cell_at(runtime != NULL ? runtime->mapCells : NULL, runtime, xCell, yCell, outWord);
}

bool Rastan_StageFlgCell(
    const RastanStageRuntime *runtime,
    uint16_t xCell,
    uint16_t yCell,
    uint16_t *outWord)
{
    return cell_at(runtime != NULL ? runtime->flgCells : NULL, runtime, xCell, yCell, outWord);
}
