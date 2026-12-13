/*
 CeimGS - Original resource loading

 Read and decode game resources and prepare stage maps and shape data.
 See LEGAL.md for copyright and licensing information.
*/

#include "resources.h"
#include <stdlib.h>
#include <string.h>
#include "rastan_lzw.h"
#include "rastan_runtime_load_map.h"

enum
{
    PACKED_CAPACITY = 262144u,
    SHAPE_CODE_CAPACITY = 1048576u,
    SHAPE_WORKSPACE_CAPACITY = 65536u
};

static int load(CeimGSReadResource read, void *user, const char *path,
    uint8_t *packed, uint8_t *out, size_t expected, int lzw,
    CeimGSResourceError *error)
{
    size_t size = 0u, decoded = 0u;
    error->path = path;
    if (!read(path, packed, PACKED_CAPACITY, &size, user) ||
        size == 0u || size > PACKED_CAPACITY)
    {
        error->status = CEIMGS_RESOURCE_READ_FAILED;
        return 0;
    }
    if (lzw)
    {
        RastanLzwStatus status = Rastan_LzwDecode(
            packed, size, out, expected, &decoded);
        if (status != RAST_LZW_OK)
        {
            error->ownerStatus = (unsigned)status;
            error->status = CEIMGS_RESOURCE_DECODE_FAILED;
            return 0;
        }
    }
    else
    {
        decoded = size;
        if (size == expected)
            memcpy(out, packed, size);
    }
    if (decoded != expected)
    {
        error->status = CEIMGS_RESOURCE_SIZE_FAILED;
        return 0;
    }
    return 1;
}

void CeimGS_FreeResources(CeimGSResources *r)
{
    if (r != NULL)
    {
        free(r->shapeCode.bytes);
        free(r);
    }
}

CeimGSResources *CeimGS_LoadResources(CeimGSReadResource read,
    void *user, CeimGSResourceError *error)
{
    CeimGSResourceError localError;
    CeimGSResources *r = NULL;
    uint8_t *packed = NULL, *map = NULL, *flg = NULL, *workspace = NULL;
    RastanShapeWorkspace ws;
    RastanShapeBuildStatus shapes;
    RastanStageRuntimeStatus stage;
    const RastanStagePhaseDescriptor *phase = Rastan_StagePhaseDescriptor(0u);
    if (error == NULL)
        error = &localError;
    memset(error, 0, sizeof(*error));
    error->status = CEIMGS_RESOURCE_ALLOCATION_FAILED;
    if (read == NULL)
    {
        error->status = CEIMGS_RESOURCE_READ_FAILED;
        return NULL;
    }
    r = (CeimGSResources *)calloc(1u, sizeof(*r));
    packed = (uint8_t *)malloc(PACKED_CAPACITY);
    map = (uint8_t *)malloc(8196u);
    flg = (uint8_t *)malloc(8196u);
    workspace = (uint8_t *)malloc(SHAPE_WORKSPACE_CAPACITY * 2u);
    if (r == NULL || packed == NULL || map == NULL || flg == NULL || workspace == NULL)
        goto fail;
    r->shapeCode.bytes = (uint8_t *)calloc(1u, SHAPE_CODE_CAPACITY);
    if (r->shapeCode.bytes == NULL)
        goto fail;
    /* $213C loader ownership: TITLE stays packed; ART is decoded at E0:7D00.
     * Audio/ending resources are outside this silent first-section boundary. */
    if (!load(read, user, "RASTAN.SYSTEM", packed, r->system00, sizeof(r->system00), 0, error) ||
        !load(read, user, "RASTAN/TITLE", packed, r->title, sizeof(r->title), 0, error) ||
        !load(read, user, "RASTAN/RASTAN1", packed, r->resident02,
              RASTAN_RASTAN1_DECODED_SIZE, 1, error) ||
        !load(read, user, "RASTAN/RASTAN2", packed, r->resident03,
              RASTAN_RASTAN2_DECODED_SIZE, 1, error) ||
        !load(read, user, "RASTAN/ART", packed, r->artE0 + 0x7D00u, 2430u, 1, error) ||
        !load(read, user, "RASTAN/RASTSHPDATA", packed, r->residentShapes,
              sizeof(r->residentShapes), 1, error) ||
        !load(read, user, phase->setPath, packed, r->stageSet, sizeof(r->stageSet), 1, error) ||
        !load(read, user, phase->mapPath, packed, map, 8196u, 1, error) ||
        !load(read, user, phase->flgPath, packed, flg, 8196u, 1, error) ||
        !load(read, user, "RASTAN/RND1SHPDATA", packed, r->roundShapes,
              20650u, 0, error) ||
        !load(read, user, "RASTAN/RNDASHPDATA", packed, r->sharedShapes,
              sizeof(r->sharedShapes), 0, error) ||
        !load(read, user, "RASTAN/BONFIRE", packed, r->bonfire, sizeof(r->bonfire), 1, error) ||
        !load(read, user, "RASTAN/THRONE", packed, r->artE0 + 0x4400u, 5264u, 1, error) ||
        !load(read, user, "RASTAN/SOUND1", packed, r->sound1, 61440u, 1, error))
        goto fail;
    /* Original boot sources: COIN at $0E, SOUND2 raw at $10,
     * SOUND3 LZW at $11 (boot handoff $0064/$0066). */
    {
        size_t n, size;
        error->path = "RASTAN/COIN";
        error->status = CEIMGS_RESOURCE_DECODE_FAILED;
        if (!read("RASTAN/COIN", packed, PACKED_CAPACITY, &size, user) ||
           Rastan_LzwDecode(packed, size, r->sampledSound, 131072u, &n) != RAST_LZW_OK)
            goto fail;
        error->path = "RASTAN/SOUND2";
        error->status = CEIMGS_RESOURCE_READ_FAILED;
        if (!read("RASTAN/SOUND2", packed, PACKED_CAPACITY, &size, user) || size > 65536u)
            goto fail;
        memcpy(r->sampledSound + 131072u, packed, size);
        error->path = "RASTAN/SOUND3";
        error->status = CEIMGS_RESOURCE_DECODE_FAILED;
        if (!read("RASTAN/SOUND3", packed, PACKED_CAPACITY, &size, user) ||
           Rastan_LzwDecode(packed, size, r->sampledSound + 196608u, 65536u, &n) != RAST_LZW_OK)
            goto fail;
    }
    if (!load(read, user, "RASTAN/SOUND4", packed, r->resident02 + 0xD400u, 5888u, 1, error))
        goto fail;
    stage = Rastan_StageRuntimeInitDecoded(&r->stage, 0u, map, 8196u, flg, 8196u);
    if (stage != RAST_STAGE_RUNTIME_OK)
    {
        error->status = CEIMGS_RESOURCE_STAGE_FAILED;
        error->path = phase->mapPath;
        error->ownerStatus = (unsigned)stage;
        goto fail;
    }
    r->initialStage = r->stage;
    r->read = read;
    r->readUser = user;
    /* $0000 bootstrap supplies $06:7000 to $3297. Keep compiled programs and
     * tables persistent: the frame renderer consumes these exact publications. */
    r->shapeCode.capacity = SHAPE_CODE_CAPACITY;
    r->shapeCode.baseAddress = 0x067000u;
    r->nextShapeCode = r->shapeCode.baseAddress;
    memset(&ws, 0, sizeof(ws));
    ws.pixels = workspace;
    ws.masks = workspace + SHAPE_WORKSPACE_CAPACITY;
    ws.capacity = SHAPE_WORKSPACE_CAPACITY;
    Rastan_ShapeMaskStateInit(&r->shapeMasks);
    Rastan_ShapeInitTablesReset(&r->shapeTables, 0u);
    shapes = Rastan_ShapeBuildTop(r->residentShapes, sizeof(r->residentShapes), 0u,
        RAST_SHAPE_BUILD_LOAD_BASE, &r->nextShapeCode, &r->shapeMasks, &ws,
        &r->shapeCode, &r->shapeTables, NULL);
    if (shapes != RAST_SHAPE_BUILD_OK)
    {
        error->status = CEIMGS_RESOURCE_SHAPES_FAILED;
        error->path = "RASTAN/RASTSHPDATA";
        error->ownerStatus = (unsigned)shapes;
        goto fail;
    }
    r->residentShapeCount = r->shapeTables.shapeCount;
    r->residentCodeEnd = r->nextShapeCode;
    /* Assign the exact authored group/index layout up front. Generated code
     * is compiled per requested facing; absent/corrupt records fail explicitly
     * instead of silently resolving through group zero. */
    {
        unsigned dir = r->sharedShapes[0] | ((unsigned)r->sharedShapes[1] << 8u);
        while (dir + 4u < sizeof(r->sharedShapes))
        {
            unsigned group = r->sharedShapes[dir] | ((unsigned)r->sharedShapes[dir + 1u] << 8u);
            unsigned q, count = 0u;
            if (group == 0xFFFFu)
                break;
            if (group == 0u || group >= 128u)
                goto fail;
            q = r->sharedShapes[dir + 2u] | ((unsigned)r->sharedShapes[dir + 3u] << 8u);
            r->groupPointer[group] = (uint16_t)q;
            while (q + 8u <= sizeof(r->sharedShapes))
            {
                if (r->sharedShapes[q + 2u] == 0xFFu && r->sharedShapes[q + 3u] == 0xFFu)
                    break;
                ++count;
                q += 8u;
            }
            if (q + 8u > sizeof(r->sharedShapes) || r->shapeTables.shapeCount + count > RAST_SHAPE_TABLE_CAPACITY)
                goto fail;
            r->shapeTables.groupBase[group] = r->shapeTables.shapeCount;
            r->groupCount[group] = (uint16_t)count;
            r->shapeTables.shapeCount = (uint16_t)(r->shapeTables.shapeCount + count);
            dir += 4u;
        }
    }
    free(workspace);
    free(flg);
    free(map);
    free(packed);
    memset(error, 0, sizeof(*error));
    return r;
fail:
    free(workspace);
    free(flg);
    free(map);
    free(packed);
    CeimGS_FreeResources(r);
    return NULL;
}

int CeimGS_RequireShape(CeimGSResources *r, uint16_t shape)
{
    unsigned group = (shape >> 8u) & 0x7Fu, local = shape & 255u, index, q, off, i;
    uint32_t pointer = 0u, next;
    uint8_t *pixels;
    bool right = (shape & 0x8000u) != 0u;
    RastanShapeWorkspace ws;
    RastanShapeCompileResult result;
    RastanShapeMaskState masks;
    uint16_t packed;
    const uint8_t *source;
    size_t sourceSize;
    if (r == NULL)
        return 0;
    index = r->shapeTables.groupBase[group] + local;
    if (group == 0u)
    {
        if (local >= r->residentShapeCount)
            return 0;
    }
    else if (r->groupPointer[group] == 0u || local >= r->groupCount[group])
        return 0;
    if (right ? r->shapeTables.rightValid[index]: r->shapeTables.leftValid[index])
        return 1;
    source = r->groupUsesRound[group] ? r->roundShapes: r->sharedShapes;
    sourceSize = r->groupUsesRound[group] ? sizeof(r->roundShapes): sizeof(r->sharedShapes);
    q = r->groupPointer[group] + local * 8u + (right ? 4u: 0u);
    for (i = 0u; i < 4u; ++i)
        pointer |= (uint32_t)source[q + i] << (i * 8u);
    if (right && pointer == 0u)
    {
        if (!CeimGS_RequireShape(r, (uint16_t)(shape & 0x7FFFu)))
            return 0;
        r->shapeTables.rightCode[index] = r->shapeTables.leftCode[index];
        r->shapeTables.rightValid[index] = 1u;
        return 1;
    }
    if (pointer < RAST_SHAPE_BUILD_LOAD_BASE)
        return 0;
    off = pointer - RAST_SHAPE_BUILD_LOAD_BASE;
    if (off + 8u > sourceSize)
        return 0;
    packed = (uint16_t)(source[off] | ((uint16_t)source[off + 1u] << 8u));
    if (off + 8u + packed > sourceSize)
        return 0;
    pixels = (uint8_t *)malloc(SHAPE_WORKSPACE_CAPACITY * 2u);
    if (pixels == NULL)
        return 0;
    memset(&ws, 0, sizeof(ws));
    ws.pixels = pixels;
    ws.masks = pixels + SHAPE_WORKSPACE_CAPACITY;
    ws.capacity = SHAPE_WORKSPACE_CAPACITY;
    masks = r->shapeMasks;
    next = r->nextShapeCode;
    if (!Rastan_ShapeCompileRecord(source + off, 8u + packed, next, &masks, &ws, &r->shapeCode, &result))
    {
        /* A lazily compiled program may reach an unsupported bank-boundary
         * emission (retail $MAKECODE uses explicit JML). Reallocate this
         * complete program in a fresh bank; never publish a partial program. */
        masks = r->shapeMasks;
        next = (next + 0xFFFFu) & 0xFF0000u;
        if (!Rastan_ShapeCompileRecord(source + off, 8u + packed, next, &masks, &ws, &r->shapeCode, &result))
        {
            free(pixels);
            return 0;
        }
    }
    free(pixels);
    r->shapeMasks = masks;
    r->nextShapeCode = result.nextCodeAddress;
    if (right)
    {
        r->shapeTables.rightCode[index] = next;
        r->shapeTables.rightValid[index] = 1u;
    }
    else
    {
        r->shapeTables.leftCode[index] = next;
        r->shapeTables.leftValid[index] = 1u;
    }
    return 1;
}

int CeimGS_RequireShapeGroup(CeimGSResources *r, uint8_t group)
{
    unsigned i;
    if (r == NULL || group == 0u || group >= 128u)
        return group == 0u;
    if (r->groupPointer[group] == 0u)
        return 0;
    for (i = 0u; i < r->groupCount[group]; ++i)
        if (!CeimGS_RequireShape(r, (uint16_t)((group << 8u) | i)) ||
           !CeimGS_RequireShape(r, (uint16_t)(0x8000u | (group << 8u) | i)))
            return 0;
    return 1;
}

/* Native phase loader: use the retail descriptor and decoded MAP/FLG owner.
 * Terrain commits last, but shape-directory publication is not transactional.
 * Callers must stop on failure rather than resume a partly rebuilt phase. */
int CeimGS_LoadPhase(CeimGSResources *r, uint8_t phase)
{
    const RastanStagePhaseDescriptor *d = Rastan_StagePhaseDescriptor(phase);
    uint8_t *packed = NULL, *set = NULL, *map = NULL, *flg = NULL, *overlay = NULL;
    size_t size, n, decodedMapSize = 0, decodedFlgSize = 0, overlaySize = 0;
    RastanStageRuntime *stage = NULL;
    int ok = 0;
    unsigned i;
    const char *paths[3];
    uint8_t *outputs[3];
    size_t capacities[3];
    /* Original phase3/4/5: RND2A, then shared RND2C terrain with
     * DCBSKEL/DCBB/DCB2 overlays respectively ($1F1C resource selection). */
    if (r == NULL || d == NULL || phase > 11u)
        return 0;
    packed = malloc(PACKED_CAPACITY);
    set = malloc(sizeof(r->stageSet));
    map = malloc(8196u);
    flg = malloc(8196u);
    stage = malloc(sizeof(*stage));
    overlay = malloc(5120u);
    if (!packed || !set || !map || !flg || !stage || !overlay)
        goto done;
    paths[0] = d->setPath;
    paths[1] = d->mapPath;
    paths[2] = d->flgPath;
    outputs[0] = set;
    outputs[1] = map;
    outputs[2] = flg;
    capacities[0] = sizeof(r->stageSet);
    capacities[1] = capacities[2] = 8196u;
    memset(set, 0, sizeof(r->stageSet));
    for (i = 0; i < 3u; ++i)
    {
        if (!r->read(paths[i], packed, PACKED_CAPACITY, &size, r->readUser) ||
           Rastan_LzwDecode(packed, size, outputs[i], capacities[i], &n) != RAST_LZW_OK)
            goto done;
        if (i == 1u)
            decodedMapSize = n;
        if (i == 2u)
            decodedFlgSize = n;
        if (i != 0u && n != (phase == 10u ? 4804u: phase == 11u ? 580u: 8196u))
            goto done;
    }
    /* Retail filename offset68 is LIGHTNING at $054000; offset6A is
     * DRAGONFLAME at $050000. Both decoded images share the stage-set backing. */
    if ((phase == 9u && (!r->read("RASTAN/LIGHTNING", packed, PACKED_CAPACITY, &size, r->readUser) ||
       Rastan_LzwDecode(packed, size, set + 0x14000u, sizeof(r->stageSet) - 0x14000u, &n) != RAST_LZW_OK || n != 38400u)) ||
       (phase == 11u && (!r->read("RASTAN/DRAGONFLAME", packed, PACKED_CAPACITY, &size, r->readUser) ||
       Rastan_LzwDecode(packed, size, set + 0x14000u, sizeof(r->stageSet) - 0x14000u, &n) != RAST_LZW_OK || n != 7680u)))
        goto done;
    if (Rastan_StageRuntimeInitDecoded(stage, phase, map, decodedMapSize, flg, decodedFlgSize) != RAST_STAGE_RUNTIME_OK)
        goto done;
    if (phase == 3u || phase == 6u || phase == 9u)
    {
        if (!r->read(phase == 3u ? "RASTAN/ENDPIC1": phase == 6u ? "RASTAN/ENDPIC2": "RASTAN/ENDPIC3", packed, PACKED_CAPACITY, &size, r->readUser) ||
           Rastan_LzwDecode(packed, size, r->roundIntro, sizeof(r->roundIntro), &n) != RAST_LZW_OK || n != sizeof(r->roundIntro))
            goto done;
    }
    if (phase != 0u && (!r->read(phase == 1u ? "RASTAN/DCBB": phase == 2u ? "RASTAN/DCB1": phase == 4u ? "RASTAN/DCBB": phase == 5u ? "RASTAN/DCB2": phase == 7u ? "RASTAN/DCBB": phase == 8u ? "RASTAN/DCB3": phase == 10u ? "RASTAN/DCBB": phase == 11u ? "RASTAN/DCB4": "RASTAN/DCBSKEL", packed, PACKED_CAPACITY, &size, r->readUser) ||
       Rastan_LzwDecode(packed, size, overlay, 5120u, &overlaySize) != RAST_LZW_OK || overlaySize != (phase == 1u ? 4290u: phase == 2u ? 0x8B6u: phase == 4u ? 4290u: phase == 5u ? 2328u: phase == 7u ? 4290u: phase == 8u ? 1232u: phase == 10u ? 4290u: phase == 11u ? 3106u: 5100u)))
        goto done;
    if (!r->read(phase >= 9u ? "RASTAN/RND4SHPDATA": phase >= 6u ? "RASTAN/RND3SHPDATA": phase >= 3u ? "RASTAN/RND2SHPDATA": "RASTAN/RND1SHPDATA",
        packed, PACKED_CAPACITY, &size, r->readUser) || size != (phase >= 9u ? 69832u: phase >= 6u ? 19722u: phase >= 3u ? 14108u: 20650u))
        goto done;
    memset(r->roundShapes, 0, sizeof(r->roundShapes));
    memcpy(r->roundShapes, packed, size);
    /* $1F1C/$3297 rebuild the selected phase's shape directories. Never keep
     * a previous round's group bases or generated programs at reused indices. */
    r->nextShapeCode = r->residentCodeEnd;
    memset(r->shapeTables.groupBase, 0, sizeof(r->shapeTables.groupBase));
    memset(r->shapeTables.leftValid + r->residentShapeCount, 0,
        sizeof(r->shapeTables.leftValid) - r->residentShapeCount);
    memset(r->shapeTables.rightValid + r->residentShapeCount, 0,
        sizeof(r->shapeTables.rightValid) - r->residentShapeCount);
    r->shapeTables.shapeCount = r->residentShapeCount;
    memset(r->groupPointer, 0, sizeof(r->groupPointer));
    memset(r->groupCount, 0, sizeof(r->groupCount));
    memset(r->groupUsesRound, 0, sizeof(r->groupUsesRound));
    /* $3297 selects the shared container directory for the current phase. */
    {
        unsigned dir = r->sharedShapes[phase * 2u] | ((unsigned)r->sharedShapes[phase * 2u + 1u] << 8u);
        while (dir + 4u < sizeof(r->sharedShapes))
        {
            unsigned group = r->sharedShapes[dir] | ((unsigned)r->sharedShapes[dir + 1u] << 8u), q, count = 0u;
            if (group == 0xFFFFu)
                break;
            if (group == 0u || group >= 128u)
                goto done;
            q = r->sharedShapes[dir + 2u] | ((unsigned)r->sharedShapes[dir + 3u] << 8u);
            if (r->groupPointer[group] == 0u)
            {
                r->groupPointer[group] = (uint16_t)q;
                while (q + 8u <= sizeof(r->sharedShapes))
                {
                    if (r->sharedShapes[q + 2u] == 0xFFu && r->sharedShapes[q + 3u] == 0xFFu)
                        break;
                    ++count;
                    q += 8u;
                }
                if (q + 8u > sizeof(r->sharedShapes) || r->shapeTables.shapeCount + count > RAST_SHAPE_TABLE_CAPACITY)
                    goto done;
                r->shapeTables.groupBase[group] = r->shapeTables.shapeCount;
                r->groupCount[group] = (uint16_t)count;
                r->shapeTables.shapeCount = (uint16_t)(r->shapeTables.shapeCount + count);
            }
            dir += 4u;
        }
    }
    if (phase >= 2u)
    {
        unsigned dir = r->roundShapes[phase * 2u] | ((unsigned)r->roundShapes[phase * 2u + 1u] << 8u);
        while (dir + 4u < sizeof(r->roundShapes))
        {
            unsigned group = r->roundShapes[dir] | ((unsigned)r->roundShapes[dir + 1u] << 8u), q, count = 0u;
            if (group == 0xFFFFu)
                break;
            if (group == 0u || group >= 128u)
                goto done;
            q = r->roundShapes[dir + 2u] | ((unsigned)r->roundShapes[dir + 3u] << 8u);
            if (r->groupPointer[group] == 0u)
            {
                r->groupPointer[group] = (uint16_t)q;
                r->groupUsesRound[group] = 1u;
                while (q + 8u <= sizeof(r->roundShapes))
                {
                    if (r->roundShapes[q + 2u] == 0xFFu && r->roundShapes[q + 3u] == 0xFFu)
                        break;
                    ++count;
                    q += 8u;
                }
                if (q + 8u > sizeof(r->roundShapes) || r->shapeTables.shapeCount + count > RAST_SHAPE_TABLE_CAPACITY)
                    goto done;
                r->shapeTables.groupBase[group] = r->shapeTables.shapeCount;
                r->groupCount[group] = (uint16_t)count;
                r->shapeTables.shapeCount = (uint16_t)(r->shapeTables.shapeCount + count);
            }
            dir += 4u;
        }
    }
    memcpy(r->stageSet, set, sizeof(r->stageSet));
    r->stage = *stage;
    memcpy(r->resident02 + 0xEC00u, overlay, overlaySize);
    ok = 1;
done:
    free(overlay);
    free(stage);
    free(flg);
    free(map);
    free(set);
    free(packed);
    return ok;
}

int CeimGS_LoadGameEnding(CeimGSResources *r)
{
    uint8_t *packed;
    size_t size = 0u, decoded = 0u;
    int ok = 0;
    if (r == NULL || r->read == NULL)
        return 0;
    packed = (uint8_t *)malloc(PACKED_CAPACITY);
    if (packed == NULL)
        return 0;
    /* Phase 12 is the retail terminal ENDPIC4 destination, not a MAP/FLG
     * stage descriptor. Keep it out of LoadPhase's gameplay-phase range. */
    if (r->read("RASTAN/ENDPIC4", packed, PACKED_CAPACITY, &size, r->readUser) &&
       size != 0u && size <= PACKED_CAPACITY &&
       Rastan_LzwDecode(packed, size, r->roundIntro, sizeof(r->roundIntro),
           &decoded) == RAST_LZW_OK && decoded == sizeof(r->roundIntro))
        ok = 1;
    free(packed);
    return ok;
}

int CeimGS_LoadOutro(CeimGSResources *r)
{
    uint8_t *packed = malloc(PACKED_CAPACITY);
    size_t size = 0u, n = 0u;
    int ok = 0;
    if (r == NULL || r->read == NULL || packed == NULL)
    {
        free(packed);
        return 0;
    }
    memset(r->endOverlay, 0, sizeof(r->endOverlay));
    if (r->read("RASTAN/END", packed, PACKED_CAPACITY, &size, r->readUser) && size <= PACKED_CAPACITY &&
       Rastan_LzwDecode(packed, size, r->endOverlay, sizeof(r->endOverlay), &n) == RAST_LZW_OK && n == 21914u &&
       r->read("RASTAN/ENDPIC", packed, PACKED_CAPACITY, &size, r->readUser) && size <= PACKED_CAPACITY &&
       Rastan_LzwDecode(packed, size, r->endPicture, sizeof(r->endPicture), &n) == RAST_LZW_OK && n == 33536u)
        ok = 1;
    free(packed);
    return ok;
}
