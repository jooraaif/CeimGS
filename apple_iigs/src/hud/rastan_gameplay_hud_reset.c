/*
 CeimGS - Gameplay HUD initialization

 Reconstruct the original gameplay display initialization and reset.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_gameplay_hud_reset.h"

#include "progression/rastan_scoreboard.h"

#include <stddef.h>

static bool valid_io(const RastanGameplayHudIo *io)
{
    return io != 0 && io->read8 != 0 && io->write8 != 0;
}

static uint16_t read16(const RastanGameplayHudIo *io, uint32_t address)
{
    uint16_t lo = io->read8(address, io->memoryUser);
    uint16_t hi = io->read8(address + 1u, io->memoryUser);
    return (uint16_t)(lo | (uint16_t)(hi << 8));
}

static void write16(
    const RastanGameplayHudIo *io,
    uint32_t address,
    uint16_t value)
{
    io->write8(address, (uint8_t)(value & 0x00FFu), io->memoryUser);
    io->write8(address + 1u, (uint8_t)(value >> 8), io->memoryUser);
}

static void copy_bytes(
    const RastanGameplayHudIo *io,
    uint32_t source,
    uint32_t destination,
    uint32_t count)
{
    uint32_t i;
    for (i = 0u; i < count; ++i)
        io->write8(destination + i, io->read8(source + i, io->memoryUser), io->memoryUser);
}

static void copy_strip_masked(
    const RastanGameplayHudIo *io,
    uint32_t sourceBase,
    uint32_t destinationBase,
    unsigned rows,
    unsigned sourceStride,
    unsigned width)
{
    uint16_t saved = read16(io, RASTAN_GAMEPLAY_HUD_C068);
    unsigned row;

    write16(
        io,
        RASTAN_GAMEPLAY_HUD_C068,
        (uint16_t)(saved & 0xFFCFu));

    for (row = 0u; row < rows; ++row)
    {
        copy_bytes(
            io,
            sourceBase + (uint32_t)row * sourceStride,
            destinationBase + (uint32_t)row * 0x00A0u,
            width);
    }

    write16(io, RASTAN_GAMEPLAY_HUD_C068, saved);
}

/* Retail X=$74B8 is an offset in STA $012000,X, so destination=$0194B8. */
static void copy_overlap_strip_masked(const RastanGameplayHudIo *io)
{
    static const uint8_t kOffsets[8] = { 0u, 2u, 4u, 6u, 8u, 10u, 12u, 13u };
    uint16_t saved = read16(io, RASTAN_GAMEPLAY_HUD_C068);
    unsigned row;
    unsigned i;

    write16(
        io,
        RASTAN_GAMEPLAY_HUD_C068,
        (uint16_t)(saved & 0xFFCFu));

    for (row = 0u; row < 12u; ++row)
    {
        uint32_t src = 0xE085C9u + (uint32_t)row * 15u;
        uint32_t dst = 0xE194B8u + (uint32_t)row * 0x00A0u;
        for (i = 0u; i < 8u; ++i)
            write16(io, dst + kOffsets[i], read16(io, src + kOffsets[i]));
    }

    write16(io, RASTAN_GAMEPLAY_HUD_C068, saved);
}

static void publish_pattern_bands(const RastanGameplayHudIo *io)
{
    static const uint16_t kBase[6] = {
        0x93C0u, 0x9460u, 0x9500u, 0x95A0u, 0x9640u, 0x96E0u
    };
    static const uint16_t kValue[6] = {
        0x6666u, 0xB6B6u, 0x0606u, 0x0606u, 0x0606u, 0x0606u
    };
    unsigned band;
    int offset;

    for (band = 0u; band < 6u; ++band)
    {
        for (offset = 0x2E; offset >= 0; offset -= 2)
        {
            write16(
                io,
                0xE10000u + (uint32_t)kBase[band] + (uint32_t)offset,
                kValue[band]);
        }
    }
}

bool Rastan_GameplayHudReset(
    const RastanGameplayHudIo *io,
    RastanGameplayHudState *state)
{
    uint16_t entryC035;
    uint32_t address;

    if (!valid_io(io) || state == 0)
        return false;

    entryC035 = read16(io, RASTAN_GAMEPLAY_HUD_C035);
    write16(
        io,
        RASTAN_GAMEPLAY_HUD_C035,
        (uint16_t)(entryC035 & 0xFFE7u));

    {
        RastanScoreboardIo scoreboardIo;
        scoreboardIo.read8 = io->read8;
        scoreboardIo.write8 = io->write8;
        scoreboardIo.user = io->memoryUser;
        if (!Rastan_ScoreboardInitializeExecute(&scoreboardIo))
            return false;
    }

    for (address = 0x019D00u; address <= 0x019FFFu; ++address)
        io->write8(address, 0u, io->memoryUser);

    for (address = 0x019D18u; address <= 0x019DB7u; ++address)
        io->write8(address, 0x01u, io->memoryUser);

    copy_bytes(io, 0x0206A9u, 0x019E00u, 64u);

    copy_strip_masked(io, 0xE08549u, 0xE19318u, 16u, 8u, 8u);

    publish_pattern_bands(io);

    state->dp46 = (uint16_t)(state->health - 1u);
    if (io->healthDisplay1804 != 0)
        io->healthDisplay1804(io->serviceUser);

    copy_overlap_strip_masked(io);

    if (io->livesRoundDisplay0AC0 != 0)
        io->livesRoundDisplay0AC0(io->serviceUser);

    copy_strip_masked(io, 0xE08449u, 0xE19310u, 16u, 8u, 8u);

    write16(
        io,
        RASTAN_GAMEPLAY_HUD_C035,
        (uint16_t)((entryC035 & 0xFFE7u) | 0x0018u));

    return true;
}

