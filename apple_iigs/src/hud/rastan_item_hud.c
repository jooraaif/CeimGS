/*
 CeimGS - Item status display

 Reconstruct the HUD indicators for collected items.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_item_hud.h"

#include <stddef.h>

static bool valid_draw(const RastanItemHudIo *io)
{
    return io != NULL && io->read16 != NULL && io->write16 != NULL;
}

static bool valid_clear(const RastanItemHudIo *io)
{
    return io != NULL && io->write16 != NULL;
}

static bool draw_grid(
    const RastanItemHudIo *io,
    uint32_t sourceBase,
    uint16_t sourceStride,
    const uint16_t *destColumns,
    size_t columns,
    uint16_t rows)
{
    uint16_t saved;
    uint16_t row;
    size_t col;

    if (!valid_draw(io))
        return false;

    saved = io->read16(RASTAN_HUD_C068, io->user);
    io->write16(RASTAN_HUD_C068, (uint16_t)(saved & 0xFFCFu), io->user);

    for (row = 0; row < rows; ++row)
    {
        for (col = 0; col < columns; ++col)
        {
            uint32_t src = sourceBase + (uint32_t)row * sourceStride + (uint32_t)(col * 2u);
            uint32_t dst = 0xE10000u + (uint32_t)destColumns[col] + (uint32_t)row * 0x00A0u;
            io->write16(dst, io->read16(src, io->user), io->user);
        }
    }

    io->write16(RASTAN_HUD_C068, saved, io->user);
    return true;
}

static bool clear_grid(
    const RastanItemHudIo *io,
    const uint16_t *destColumns,
    size_t columns,
    uint16_t rows)
{
    uint16_t row;
    size_t col;

    if (!valid_clear(io))
        return false;

    for (row = 0; row < rows; ++row)
    {
        for (col = 0; col < columns; ++col)
        {
            uint32_t dst = 0xE10000u + (uint32_t)destColumns[col] + (uint32_t)row * 0x00A0u;
            io->write16(dst, 0u, io->user);
        }
    }
    return true;
}

uint32_t Rastan_HudDefenseSource(uint16_t mode)
{
    static const uint16_t source[3] = { 0x8270u, 0x82E0u, 0x8200u };
    if (mode >= 3u)
        return 0u;
    return 0xE00000u + source[mode];
}

bool Rastan_HudRingDraw(const RastanItemHudIo *io)
{
    static const uint16_t dst[3] = { 0x949Du, 0x949Fu, 0x94A0u };
    uint16_t saved;
    uint16_t row;
    if (!valid_draw(io))
        return false;
    saved = io->read16(RASTAN_HUD_C068, io->user);
    io->write16(RASTAN_HUD_C068, (uint16_t)(saved & 0xFFCFu), io->user);
    for (row = 0; row < 13u; ++row)
    {
        uint32_t src = 0xE08350u + (uint32_t)row * 5u;
        uint32_t dy = (uint32_t)row * 0xA0u;
        io->write16(0xE10000u + dst[0] + dy, io->read16(src + 0u, io->user), io->user);
        io->write16(0xE10000u + dst[1] + dy, io->read16(src + 2u, io->user), io->user);
        io->write16(0xE10000u + dst[2] + dy, io->read16(src + 3u, io->user), io->user);
    }
    io->write16(RASTAN_HUD_C068, saved, io->user);
    return true;
}

bool Rastan_HudNecklaceDraw(const RastanItemHudIo *io)
{
    static const uint16_t dst[4] = { 0x9405u, 0x9407u, 0x9409u, 0x940Bu };
    return draw_grid(io, 0xE08391u, 8u, dst, 4u, 14u);
}

bool Rastan_HudRodDraw(const RastanItemHudIo *io)
{
    static const uint16_t dst[3] = { 0x94AFu, 0x94B1u, 0x94B3u };
    return draw_grid(io, 0xE08401u, 6u, dst, 3u, 12u);
}

bool Rastan_HudDefenseDraw(const RastanItemHudIo *io, uint16_t mode)
{
    static const uint16_t dst[4] = { 0x93F2u, 0x93F4u, 0x93F6u, 0x93F8u };
    uint32_t source = Rastan_HudDefenseSource(mode);
    if (source == 0u)
        return false;
    return draw_grid(io, source, 8u, dst, 4u, 14u);
}

bool Rastan_HudRingClear(const RastanItemHudIo *io)
{
    static const uint16_t dst[3] = { 0x949Du, 0x949Fu, 0x94A0u };
    return clear_grid(io, dst, 3u, 13u);
}

bool Rastan_HudNecklaceClear(const RastanItemHudIo *io)
{
    static const uint16_t dst[4] = { 0x9405u, 0x9407u, 0x9409u, 0x940Bu };
    return clear_grid(io, dst, 4u, 14u);
}

bool Rastan_HudRodClear(const RastanItemHudIo *io)
{
    static const uint16_t dst[3] = { 0x94AFu, 0x94B1u, 0x94B3u };
    return clear_grid(io, dst, 3u, 12u);
}

bool Rastan_HudDefenseClear(const RastanItemHudIo *io)
{
    static const uint16_t dst[4] = { 0x93F2u, 0x93F4u, 0x93F6u, 0x93F8u };
    return clear_grid(io, dst, 4u, 14u);
}
