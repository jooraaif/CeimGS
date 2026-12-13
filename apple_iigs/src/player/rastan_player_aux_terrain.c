/*
 CeimGS - Player auxiliary terrain checks

 Reconstruct supplementary terrain probes used by player movement.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_aux_terrain.h"

#define ROW_TABLE 0xE1A000u
#define MAP_BASE  0x063000u

static uint16_t Read(const RastanTerrainMemory *memory, uint32_t address)
{
    if (!memory || !memory->readWord24)
        return 0u;
    return memory->readWord24(address & 0x00FFFFFFu, memory->user);
}

static uint16_t ColumnOffset(uint16_t x)
{
    return (uint16_t)((x & 0xFFF0u) >> 3);
}

RastanPlayerAuxTerrainResult Rastan_PlayerRect1000Probe9C00(
    uint16_t playerX,
    uint16_t playerY,
    const RastanTerrainMemory *memory)
{
    RastanPlayerAuxTerrainResult r = {0u, 0u, 0u, 0u, 0u, false};
    uint16_t rowY;
    uint16_t rowBase;
    uint16_t leftOffset;
    uint16_t rightOffset;
    uint16_t mapOffset;
    uint16_t common;

    /* Shipping first rejects negative playerY before applying top=-14. */
    if ((int16_t)playerY < 0)
        return r;
    rowY = (uint16_t)(playerY - 14u);
    if ((int16_t)rowY < 0)
        return r;

    rowBase = Read(memory, ROW_TABLE + (uint16_t)(rowY << 1));
    leftOffset = ColumnOffset((uint16_t)(playerX - 4u));
    mapOffset = (uint16_t)(rowBase + leftOffset);
    r.firstMapAddress = MAP_BASE + mapOffset;
    r.firstRawWord = Read(memory, r.firstMapAddress);

    rightOffset = ColumnOffset((uint16_t)(playerX + 3u));
    if (rightOffset != leftOffset)
        mapOffset = (uint16_t)(mapOffset + 2u);
    r.secondMapAddress = MAP_BASE + mapOffset;
    r.secondRawWord = Read(memory, r.secondMapAddress);
    r.secondSampleRead = true;

    common = (uint16_t)(r.firstRawWord & r.secondRawWord);
    if ((int16_t)common < 0)
        r.resultWord = 0u;
    else
        r.resultWord = (uint16_t)(common & 0x1000u);
    return r;
}

RastanPlayerAuxTerrainResult Rastan_PlayerAux0400Probe9CD2(
    uint16_t playerX,
    uint16_t playerY,
    const RastanTerrainMemory *memory)
{
    RastanPlayerAuxTerrainResult r = {0u, 0u, 0u, 0u, 0u, false};
    const uint16_t rowY = (uint16_t)(playerY + 25u);
    const uint16_t rowBase = Read(memory, ROW_TABLE + (uint16_t)(rowY << 1));
    const uint16_t leftOffset = ColumnOffset((uint16_t)(playerX - 4u));
    const uint16_t mapOffset = (uint16_t)(rowBase + leftOffset);

    r.firstMapAddress = MAP_BASE + mapOffset;
    r.secondMapAddress = MAP_BASE + (uint16_t)(mapOffset + 2u);
    r.firstRawWord = Read(memory, r.firstMapAddress);
    r.secondRawWord = Read(memory, r.secondMapAddress);
    r.secondSampleRead = true;
    r.resultWord = (uint16_t)((r.firstRawWord | r.secondRawWord) & 0x0400u);
    return r;
}
