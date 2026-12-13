/*
 CeimGS - Breakable stage state

 Track native breakable object changes within the stage.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_breakable_stage_state.h"

bool Rastan_BreakableStageStateCanMutate(
    const RastanBreakableStageStateServices *services)
{
    return services != 0 && services->read16 != 0 && services->write16 != 0;
}

/* Breakable objects alter the terrain flag word in place, preserving
 * its other metadata. Their visual destruction alone is not sufficient
 * to remove the blocking behavior from the terrain probes. */
bool Rastan_BreakableStageStateSetFlgBit15(
    const RastanBreakableStageStateServices *services,
    uint16_t xtra1ByteOffset,
    bool setBit15)
{
    uint32_t address;
    uint16_t value;

    if (!Rastan_BreakableStageStateCanMutate(services))
        return false;

    address = (uint32_t)RAST_BREAKABLE_FLG_BASE + xtra1ByteOffset;
    value = services->read16(address, services->user);
    if (setBit15)
        value = (uint16_t)(value | 0x8000u);
    else
        value = (uint16_t)(value & 0x7FFFu);
    services->write16(address, value, services->user);
    return true;
}

/* Separate resident persistence bookkeeping from the mutable FLG grid.
 * XTRA5 names the supported resident state word; OR in the low-byte
 * marker without discarding its high byte. */
bool Rastan_BreakableStageStateMarkBroken(
    const RastanBreakableStageStateServices *services,
    uint16_t xtra5ResidentAddress)
{
    uint32_t address;
    uint16_t value;

    if (!Rastan_BreakableStageStateCanMutate(services))
        return false;

    if (xtra5ResidentAddress == 0x4737u)
        address = RAST_BREAKABLE_RESIDENT_4737;
    else if (xtra5ResidentAddress == 0x60DDu)
        address = RAST_BREAKABLE_RESIDENT_60DD;
    else
        return false;

    value = services->read16(address, services->user);
    services->write16(address, (uint16_t)(value | 0x00FFu), services->user);
    return true;
}
