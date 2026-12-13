/*
 CeimGS - Breakable stage state interface

 Types and declarations for breakable stage state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_BREAKABLE_STAGE_STATE_H
#define RASTAN_BREAKABLE_STAGE_STATE_H

#include <stdbool.h>
#include <stdint.h>

enum
{
    RAST_BREAKABLE_FLG_BASE = 0x063000u,
    RAST_BREAKABLE_RESIDENT_4737 = 0x024737u,
    RAST_BREAKABLE_RESIDENT_60DD = 0x0260DDu
};

typedef uint16_t (*RastanBreakableStageRead16Fn)(uint32_t address24, void *user);
typedef void (*RastanBreakableStageWrite16Fn)(uint32_t address24, uint16_t value, void *user);

typedef struct RastanBreakableStageStateServices
{
    RastanBreakableStageRead16Fn read16;
    RastanBreakableStageWrite16Fn write16;
    void *user;
} RastanBreakableStageStateServices;

bool Rastan_BreakableStageStateCanMutate(
    const RastanBreakableStageStateServices *services);

/* Retail read/modify/write at $06:3000 + XTRA1. */
bool Rastan_BreakableStageStateSetFlgBit15(
    const RastanBreakableStageStateServices *services,
    uint16_t xtra1ByteOffset,
    bool setBit15);

/*
 * Retail accepted-hit mutation word[XTRA5] |= $00FF.
 * Shipping type-$0A constructors prove XTRA5 is only $4737 or $60DD.
 */
bool Rastan_BreakableStageStateMarkBroken(
    const RastanBreakableStageStateServices *services,
    uint16_t xtra5ResidentAddress);

#endif
