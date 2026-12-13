/*
 CeimGS - Vertical tile updates interface

 Types and declarations for vertical tile updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_UPDATEV_RENDERER_H
#define RASTAN_UPDATEV_RENDERER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RASTAN_UPDATEV4_ENTRY24        UINT32_C(0x03CCD1)
#define RASTAN_UPDATEV2_ENTRY24        UINT32_C(0x03CFA9)
#define RASTAN_UPDATEV_ROW_LOOKUP24    UINT32_C(0xE1A000)
#define RASTAN_UPDATEV_MAP_PREV24      UINT32_C(0x064FFF)
#define RASTAN_UPDATEV_MAP24           UINT32_C(0x065000)
#define RASTAN_UPDATEV_LINES           160u
#define RASTAN_UPDATEV_SCREEN_STRIDE   UINT16_C(0x00A0)

typedef uint16_t (*RastanUpdateVReadWord24)(uint32_t address24, void *user);
typedef bool (*RastanUpdateVWriteWord16)(uint16_t address, uint16_t value, void *user);

typedef struct RastanUpdateVRequest
{
    uint16_t screenAddress;
    uint16_t worldX;
    uint16_t worldY;
    uint16_t mapWidthBytes;
} RastanUpdateVRequest;

typedef struct RastanUpdateVResult
{
    size_t linesRendered;
    size_t wordsWritten;
    uint16_t firstWriteAddress;
    uint16_t lastWriteAddress;
    uint16_t finalMapPointer;
    uint16_t finalCharLine;
    bool usedSplitV2Path;
} RastanUpdateVResult;

/* Portable effects of released RASTAN2 $03:CFA9 UPDATEV2. */
bool Rastan_UpdateV2Execute(
    const RastanUpdateVRequest *request,
    RastanUpdateVReadWord24 readWord24,
    RastanUpdateVWriteWord16 writeWord16,
    void *user,
    RastanUpdateVResult *outResult);

/* Portable effects of released RASTAN2 $03:CCD1 UPDATEV4. */
bool Rastan_UpdateV4Execute(
    const RastanUpdateVRequest *request,
    RastanUpdateVReadWord24 readWord24,
    RastanUpdateVWriteWord16 writeWord16,
    void *user,
    RastanUpdateVResult *outResult);

#endif
