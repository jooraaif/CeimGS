/*
 CeimGS - Resource loading interface

 Resource banks, stage data, host read callbacks and error reporting.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_RESOURCES_H
#define CEIMGS_RESOURCES_H

#include <stddef.h>
#include <stdint.h>
#include "rastan_stage_runtime.h"
#include "rastan_shape_build.h"

/* The platform supplies file bytes. The reconstructed owners decode/interpret them. */
typedef int (*CeimGSReadResource)(const char *path, uint8_t *out,
                                    size_t capacity, size_t *size, void *user);
typedef enum CeimGSResourceStatus
{
    CEIMGS_RESOURCE_OK = 0,
    CEIMGS_RESOURCE_ALLOCATION_FAILED,
    CEIMGS_RESOURCE_READ_FAILED,
    CEIMGS_RESOURCE_DECODE_FAILED,
    CEIMGS_RESOURCE_SIZE_FAILED,
    CEIMGS_RESOURCE_STAGE_FAILED,
    CEIMGS_RESOURCE_SHAPES_FAILED
} CeimGSResourceStatus;

typedef struct CeimGSResourceError
{
    CeimGSResourceStatus status;
    const char *path;
    unsigned ownerStatus;
} CeimGSResourceError;

/* Loaded original resource banks plus the active phase's decoded map and
 * sprite compilation state. The host owns these allocations; sessions borrow
 * them. Generated shape code is stored as data, not native x86/x64 code. */
typedef struct CeimGSResources
{
    CeimGSReadResource read;
    void *readUser;
    uint8_t system00[13651];
    uint8_t resident02[65536];
    uint8_t resident03[65536];
    uint8_t artE0[65536];
    uint8_t title[4975];
    uint8_t bonfire[32768];
    uint8_t roundIntro[32000];
    uint8_t endOverlay[65536], endPicture[33536];
    uint8_t sound1[65536];
    uint8_t sampledSound[262144]; /* banks $0E..$11 */
    uint8_t residentShapes[49990];
    uint8_t stageSet[142848];
    uint8_t roundShapes[69832];
    uint8_t sharedShapes[133747];
    RastanStageRuntime stage;
    RastanStageRuntime initialStage;
    RastanShapeInitTables shapeTables;
    RastanShapeMaskState shapeMasks;
    RastanShapeCodeBuffer shapeCode;
    /* Separate the permanent compiled shapes from phase-dependent shapes. */
    uint32_t nextShapeCode, residentCodeEnd;
    uint16_t residentShapeCount;
    uint16_t groupPointer[128], groupCount[128];
    uint8_t groupUsesRound[128];
} CeimGSResources;

/* Transactional: no partially loaded resource set is returned. Caller owns result. */
CeimGSResources *CeimGS_LoadResources(CeimGSReadResource read,
    void *user, CeimGSResourceError *error);
int CeimGS_LoadPhase(CeimGSResources *resources, uint8_t phase);
/* Load the terminal ENDPIC4 narrative resource without a gameplay phase. */
int CeimGS_LoadGameEnding(CeimGSResources *resources);
int CeimGS_LoadOutro(CeimGSResources *resources);
int CeimGS_RequireShape(CeimGSResources *resources, uint16_t shape);
int CeimGS_RequireShapeGroup(CeimGSResources *resources, uint8_t group);
void CeimGS_FreeResources(CeimGSResources *resources);

#endif
