/*
 CeimGS - Runtime resource map interface

 Types and declarations for runtime resource map.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RUNTIME_LOAD_MAP_H
#define RASTAN_RUNTIME_LOAD_MAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Final shipping Disk-A loader ownership recovered from RASTAN.SYSTEM.
 *
 * The loader's pathname pointer table begins at $00:24FF.  The boot loop at
 * $00:213C starts with Y=$004A (filename index 37) and advances by two bytes.
 * Its parallel destination table is read at $00:216B,Y and its per-resource
 * loader-entry table at $00:2187,Y.
 */

enum
{
    RASTAN_LOADER_RAW = 0x2474,
    RASTAN_LOADER_LZW = 0x29AB
};

typedef struct RastanBootResourceLoad
{
    uint8_t filenameIndex;
    uint16_t filenameTableByteOffset;
    uint16_t loaderEntry;
    uint16_t encodedDestination;
    const char *path;
} RastanBootResourceLoad;

extern const RastanBootResourceLoad g_rastanBootResourceLoads[13];
extern const size_t g_rastanBootResourceLoadCount;

/*
 * Destination encoding used by the shipping boot loop:
 *   high byte = destination bank, low byte = destination $xx00 page.
 *
 * A high byte in $80..$DF has bit $80 used as the retry/disk-service flag;
 * the live bank is then highByte & $7F.  Banks $E0..$FF are literal and are
 * not masked because the shipping code branches around that retry path.
 */
uint32_t rastanFinalDecodeBootDestination(uint16_t encodedDestination,
                                          bool *requiresRetryService);

const RastanBootResourceLoad *rastanFinalFindBootResource(uint8_t filenameIndex);

/* Proven final runtime ownership. */
#define RASTAN_RASTAN1_RUNTIME_BASE       UINT32_C(0x020000)
#define RASTAN_RASTAN1_DECODED_SIZE       UINT32_C(53798)
#define RASTAN_RASTAN1_RUNTIME_LAST       UINT32_C(0x02D225)

#define RASTAN_RASTAN2_RUNTIME_BASE       UINT32_C(0x030000)
#define RASTAN_RASTAN2_DECODED_SIZE       UINT32_C(65518)
#define RASTAN_RASTAN2_RUNTIME_LAST       UINT32_C(0x03FFED)

#define RASTAN_RASTAN1_DCB_TABLE          UINT32_C(0x023414)
#define RASTAN_RASTAN1_DCB52_HANDLER      UINT32_C(0x02773B)
#define RASTAN_RASTAN2_ROPE_RENDERER      UINT32_C(0x039A69)
#define RASTAN_RASTAN2_ROPE_PROFILE       UINT32_C(0x039C87)

#endif
