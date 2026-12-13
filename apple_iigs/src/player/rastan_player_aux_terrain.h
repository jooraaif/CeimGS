/*
 CeimGS - Player auxiliary terrain checks interface

 Types and declarations for player auxiliary terrain checks.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_AUX_TERRAIN_H
#define RASTAN_PLAYER_AUX_TERRAIN_H

#include <stdbool.h>
#include <stdint.h>

#include "mechanics/rastan_terrain_primitives.h"

#define RASTAN_PLAYER_RECT_PROBE_ADDR 0x029C00u
#define RASTAN_PLAYER_AUX_PROBE_ADDR  0x029CD2u

typedef struct RastanPlayerAuxTerrainResult
{
    uint16_t resultWord;
    uint32_t firstMapAddress;
    uint32_t secondMapAddress;
    uint16_t firstRawWord;
    uint16_t secondRawWord;
    bool secondSampleRead;
} RastanPlayerAuxTerrainResult;

/*
 * Exact standard-player call form of retail RASTAN1 $02:9C00 after $9AB4.
 * The helper samples the row at playerY-14, ANDs the left/right map words,
 * returns zero if the common word is negative, otherwise returns bit $1000.
 */
RastanPlayerAuxTerrainResult Rastan_PlayerRect1000Probe9C00(
    uint16_t playerX,
    uint16_t playerY,
    const RastanTerrainMemory *memory);

/*
 * Exact retail RASTAN1 $02:9CD2.  This helper calls $9AB4 internally, samples
 * the bottom row playerY+25, ORs the map word at the left-cell address with
 * the immediately following map word, and returns only bit $0400.
 */
RastanPlayerAuxTerrainResult Rastan_PlayerAux0400Probe9CD2(
    uint16_t playerX,
    uint16_t playerY,
    const RastanTerrainMemory *memory);

#endif
