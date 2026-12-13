/*
 CeimGS - Camera movement blockers interface

 Types and declarations for camera movement blockers.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CAMERA_BLOCKERS_H
#define RASTAN_CAMERA_BLOCKERS_H

#include <stdbool.h>
#include <stdint.h>

#include "mechanics/rastan_terrain_primitives.h"

#define RASTAN_CAMERA_CHKRIGHT_ADDR 0x03CC02u
#define RASTAN_CAMERA_CHKLEFT_ADDR  0x03CC2Eu
#define RASTAN_CAMERA_CHKUP_ADDR    0x03CC57u
#define RASTAN_CAMERA_CHKDOWN_ADDR  0x03CC80u

#define RASTAN_CAMERA_ROW_TABLE_BASE 0xE1A000u
#define RASTAN_CAMERA_MAP_WORD_BASE  0x063000u
#define RASTAN_CAMERA_BLOCK_MASK     0x4000u

typedef struct RastanCameraBlockers
{
    bool right;
    bool left;
    bool up;
    bool down;
} RastanCameraBlockers;

/* Exact shipping carry result of RASTAN2 $03:CC02..$03:CCAD. */
bool Rastan_CameraCheckRight(uint16_t virtualX,
                                  uint16_t virtualY,
                                  const RastanTerrainMemory *memory);
bool Rastan_CameraCheckLeft(uint16_t virtualX,
                                 uint16_t virtualY,
                                 const RastanTerrainMemory *memory);
bool Rastan_CameraCheckUp(uint16_t virtualX,
                               uint16_t virtualY,
                               const RastanTerrainMemory *memory);
bool Rastan_CameraCheckDown(uint16_t virtualX,
                                 uint16_t virtualY,
                                 const RastanTerrainMemory *memory);

RastanCameraBlockers Rastan_CameraReadBlockers(
    uint16_t virtualX,
    uint16_t virtualY,
    const RastanTerrainMemory *memory);

#endif
