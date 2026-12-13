/*
 CeimGS - Stage checkpoints interface

 Types and declarations for stage checkpoints.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CHECKPOINTS_H
#define RASTAN_CHECKPOINTS_H

#include <stdint.h>

typedef struct RastanCheckpointDef
{
    uint16_t minX, maxX;
    uint16_t minY, maxY;
    uint16_t playerX, playerY;
    uint16_t face;
    uint16_t viewX, viewY;
    uint16_t palettePtr;
} RastanCheckpointDef;

typedef struct RastanPhaseCheckpointRange
{
    uint16_t first;
    uint16_t count;
} RastanPhaseCheckpointRange;

#define RASTAN_CHECKPOINT_COUNT 35u

extern const RastanCheckpointDef g_rastanCheckpoints[RASTAN_CHECKPOINT_COUNT];
extern const RastanPhaseCheckpointRange g_rastanPhaseCheckpointRanges[12];

const RastanCheckpointDef *Rastan_FindCheckpoint(
    uint16_t phase, uint16_t playerX, uint16_t playerY);

#endif
