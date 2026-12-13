/*
 CeimGS - Scroll dispatch definitions

 Shared scroll operation identifiers and dispatch interfaces.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SCROLL_DISPATCH_H
#define RASTAN_SCROLL_DISPATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Pass33 retail scroll-dispatch tables.
 * SCROLTYP is an even byte offset into the retail tables, not a C index.
 */
#define RASTAN_SCROLL_OFFSET_ADDR       UINT32_C(0x022A31)
#define RASTAN_SCROLL_TYPE_ADDR         UINT32_C(0x022A33)
#define RASTAN_SCROLL_OFFSET_TABLE_ADDR UINT32_C(0x022A61)
#define RASTAN_SCROLL_SIZE_TABLE_ADDR   UINT32_C(0x022A7F)
#define RASTAN_SCROLL_TARGET_TABLE_ADDR UINT32_C(0x020371)
#define RASTAN_SCROLL_CODE_COUNT        15u

typedef enum RastanScrollCode
{
    RASTAN_SCROLL_BLIT       = 0x00,
    RASTAN_SCROLL_LEFT2      = 0x02,
    RASTAN_SCROLL_RIGHT2     = 0x04,
    RASTAN_SCROLL_UP         = 0x06,
    RASTAN_SCROLL_DOWN       = 0x08,
    RASTAN_SCROLL_LEFT4      = 0x0A,
    RASTAN_SCROLL_RIGHT4     = 0x0C,
    RASTAN_SCROLL_DOWNLEFT4  = 0x0E,
    RASTAN_SCROLL_UPLEFT4    = 0x10,
    RASTAN_SCROLL_DOWNRIGHT4 = 0x12,
    RASTAN_SCROLL_UPRIGHT4   = 0x14,
    RASTAN_SCROLL_DOWNLEFT2  = 0x16,
    RASTAN_SCROLL_UPLEFT2    = 0x18,
    RASTAN_SCROLL_DOWNRIGHT2 = 0x1A,
    RASTAN_SCROLL_UPRIGHT2   = 0x1C
} RastanScrollCode;

typedef struct RastanScrollDispatchEntry
{
    uint16_t code;
    uint16_t offsetValue;
    uint16_t sizeValue;
    uint32_t targetAddress;
} RastanScrollDispatchEntry;

/* Return the immutable 15-entry retail table in SCROLTYP order. */
const RastanScrollDispatchEntry *Rastan_ScrollDispatchTable(size_t *count);

/* Lookup accepts only the released even public codes $00..$1C. */
bool Rastan_ScrollDispatchLookup(uint16_t code,
                                      RastanScrollDispatchEntry *outEntry);

#endif
