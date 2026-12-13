/*
 CeimGS - Horizontal tile updates interface

 Types and declarations for horizontal tile updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_UPDATEH_RENDERER_H
#define RASTAN_UPDATEH_RENDERER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RASTAN_UPDATEH_ENTRY24          UINT32_C(0x03E712)
#define RASTAN_UPDATEH_ROW_LOOKUP24     UINT32_C(0xE1A000)
#define RASTAN_UPDATEH_MAP_PREV24       UINT32_C(0x064FFF)
#define RASTAN_UPDATEH_MAP24            UINT32_C(0x065000)
#define RASTAN_UPDATEH_WORDS_PER_LINE   65u
#define RASTAN_UPDATEH_PAYLOAD_WORDS    64u

typedef uint16_t (*RastanUpdateHReadWord24)(uint32_t address24, void *user);
typedef bool (*RastanUpdateHWriteWord16)(uint16_t address, uint16_t value, void *user);

typedef struct RastanUpdateHRequest
{
    uint16_t stackAddress;
    uint16_t worldX;
    uint16_t worldY;
    uint16_t lineCount;
    uint16_t mapWidthBytes;
} RastanUpdateHRequest;

typedef struct RastanUpdateHResult
{
    size_t wordsWritten;
    size_t payloadWordsWritten;
    uint16_t firstWriteAddress;
    uint16_t lastWriteAddress;
    uint16_t finalMapPointer;
    uint16_t finalCharRowByteOffset;
} RastanUpdateHResult;

/*
 * Portable execution of released RASTAN2 $03:E712..$03:E891.
 * The callback addresses are literal 24-bit commercial memory addresses.
 * Stack writes use the 16-bit temporary stack address supplied in A by retail.
 */
bool Rastan_UpdateHExecute(
    const RastanUpdateHRequest *request,
    RastanUpdateHReadWord24 readWord24,
    RastanUpdateHWriteWord16 writeWord16,
    void *user,
    RastanUpdateHResult *outResult);

#endif
