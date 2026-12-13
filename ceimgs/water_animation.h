/*
 CeimGS - Waterfall presentation

 Select and animate designated waterfall tiles without changing terrain behavior.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_WATER_ANIMATION_H
#define CEIMGS_WATER_ANIMATION_H
#include <stdint.h>
#include <stdbool.h>

/* P.02c: operator-selected visible 1A, 3A and 4A waterfalls. MAP matches prevent
 * unrelated instances of shared SET tiles from being animated. These
 * are visual locations, never terrain or gameplay classifications. */
static inline bool CeimGS_WaterCell(unsigned phase, unsigned x, unsigned y, uint16_t map)
{
    static const uint16_t cells[7][5] =
    {
        {0x009E, 0x004F, 0x009F, 0x0050, 0x00A0},
        {0x0051, 0x0052, 0x0053, 0x0052, 0x0054},
        {0x0055, 0x0056, 0x0057, 0x0058, 0xFFFF},
        {0x0051, 0x0057, 0x0059, 0x004A, 0xFFFF},
        {0x0048, 0x0059, 0x0059, 0x0045, 0xFFFF},
        {0xFFFF, 0x0055, 0x0059, 0x0045, 0xFFFF},
        {0xFFFF, 0x0055, 0x0059, 0x0045, 0xFFFF}
    };
    /* Later R1A waterfall group: only the visible cells selected by the
     * operator, including mixed edges. FFFF marks deliberately absent cells. */
    static const uint16_t later[5][11] =
    {
        {0x00D9, 0x004F, 0x00DA, 0x0050, 0x00DB, 0x0065, 0xFFFF, 0x0068, 0x00DB, 0x0050, 0x00DE},
        {0x0051, 0x0052, 0x0053, 0x0052, 0x0059, 0x0066, 0xFFFF, 0x0067, 0x0056, 0x0057, 0x0054},
        {0x0055, 0x0056, 0x0057, 0x0056, 0x0059, 0x0059, 0x0064, 0x0056, 0x0057, 0x0058, 0xFFFF},
        {0x0051, 0x0057, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0x0057, 0x0059, 0x0058, 0xFFFF},
        {0x0048, 0x0059, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0x0059, 0x0059, 0x0058, 0xFFFF}
    };

    static const uint16_t round3[5][15] =
    {
        {0x008A, 0x002A, 0x002B, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF},
        {0x0031, 0x002C, 0x002D, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0x002A, 0x002B, 0x008C},
        {0x002E, 0x0032, 0x002F, 0x008B, 0x002A, 0x002B, 0x008B, 0x002A, 0x002B, 0x008B, 0x002A, 0x002B, 0x002C, 0x002D, 0x0034},
        {0xFFFF, 0xFFFF, 0x002F, 0x0030, 0x002C, 0x002D, 0x0032, 0x002C, 0x002D, 0x002F, 0x002C, 0x002D, 0x002F, 0x002F, 0x0033},
        {0xFFFF, 0xFFFF, 0x002F, 0x002F, 0x002F, 0x002F, 0x002F, 0x002F, 0x002F, 0x002F, 0x002F, 0x002F, 0x002F, 0xFFFF, 0xFFFF}
    };

    static const uint16_t round4[6][21] =
    {
        {0x0013, 0x0004, 0x0014, 0x0060, 0x0005, 0x0060, 0x0005, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF},
        {0x0002, 0x0009, 0x0008, 0x0006, 0x0007, 0x0006, 0x0007, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF},
        {0x0003, 0x0008, 0x000A, 0x0008, 0x0008, 0x0008, 0x0008, 0x0015, 0x0060, 0x0005, 0x0004, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0x0060, 0x0005, 0x005D, 0x005E, 0x0015, 0x005F},
        {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0x0008, 0x000B, 0x0006, 0x0007, 0x0009, 0x0014, 0x0060, 0x0005, 0x005C, 0x0006, 0x0007, 0x000B, 0x000A, 0x0008, 0x000C},
        {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0x0008, 0x0008, 0x0008, 0x0008, 0x0008, 0x000B, 0x0006, 0x0007, 0x000B, 0x0008, 0x0008, 0x0008, 0x0008, 0x000D, 0xFFFF},
        {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0x0008, 0x0008, 0x0008, 0x0008, 0x0008, 0x0008, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}
    };

    if (map == 0xFFFFu)
        return false;

    if (phase == 6u && x >= 90u && x <= 104u && y >= 11u && y <= 15u)
        return round3[y - 11u][x - 90u] == map;

    if (phase == 9u && x >= 22u && x <= 42u && y >= 8u && y <= 13u)
        return round4[y - 8u][x - 22u] == map;

    if (phase != 0u)
        return false;

    if (x >= 57u && x <= 61u && y >= 9u && y <= 15u)
        return cells[y - 9u][x - 57u] == map;

    if (x >= 175u && x <= 185u && y >= 5u && y <= 9u)
        return later[y - 5u][x - 175u] == map;

    return false;
}

static inline bool CeimGS_WaterPhase(unsigned phase)
{
    return phase == 0u || phase == 6u || phase == 9u;
}

typedef struct CeimGSWaterColors
{
    unsigned highlight, dim;
    bool valid;
    unsigned greenDim;
    bool greenValid;
} CeimGSWaterColors;

/* R1A on the Apple IIgs has green water with near-white foam, not
 * the arcade's cyan water. Select the original near-white and bright
 * green indices from the native 12-bit palette. No palette writes.
 * The screenshot establishes the color family, not the exact indices. */
static inline CeimGSWaterColors CeimGS_WaterColors(const uint8_t palette[32])
{
    CeimGSWaterColors c = {0};
    unsigned white = 0u, green = 0u;

    for (unsigned i = 0u; i < 16u; ++i)
    {
        const unsigned v = palette[i * 2u] | ((unsigned)palette[i * 2u + 1u] << 8);
        const unsigned r = (v >> 8) & 15u, g = (v >> 4) & 15u, b = v & 15u;
        const unsigned min = r < g ? (r < b ? r : b) : (g < b ? g : b);
        const unsigned max = r > g ? (r > b ? r : b) : (g > b ? g : b);
        const unsigned light = r + g + b;

        /* Avoid yellow rock highlights and ordinary gray shadows. */
        if (min >= 12u && max - min <= 2u && light > white)
        {
            white = light;
            c.highlight = i;
        }

        /* Require a predominantly green shade, excluding cyan and yellow. */
        if (g >= 8u && r <= 3u && b <= 3u && g > green)
        {
            green = g;
            c.dim = i;
        }
    }

    c.valid = white != 0u && green != 0u && c.highlight != c.dim;

    /* A second pass finds the nearest darker native green without
     * changing the accepted white/bright-green pair. If unavailable,
     * retain the accepted foam-only effect. */
    unsigned darker = 0u;

    if (c.valid)
        for (unsigned i = 0u; i < 16u; ++i)
        {
            const unsigned v = palette[i * 2u] | ((unsigned)palette[i * 2u + 1u] << 8);
            const unsigned r = (v >> 8) & 15u, g = (v >> 4) & 15u, b = v & 15u;

            if (g >= 4u && r <= 3u && b <= 3u && g >= r + 2u && g >= b + 2u &&
                g < green && g > darker)
            {
                darker = g;
                c.greenDim = i;
            }
        }

    c.greenValid = c.valid && darker != 0u;

    return c;
}

/* A deterministic world-position hash chooses roughly one eighth of
 * the original bright-green pixels. This is a fixed spatial mask, not
 * gameplay RNG; scrolling does not move it relative to the scenery. */
static inline bool CeimGS_WaterGreenSample(unsigned x, unsigned y)
{
    uint32_t v = (uint32_t)x * 0x9E3779B1u ^ (uint32_t)y * 0x85EBCA77u;

    v ^= v >> 16u;
    v *= 0x7FEB352Du;
    v ^= v >> 15u;

    return (v & 7u) == 0u;
}

/* White foam retains its accepted four-phase pattern. A sparse subset
 * of original bright-green pixels alternates with the nearest darker
 * native green, offset by one phase. Original dark green never changes.
 * 20 native updates/s: two ticks per phase, four phases per cycle. */
static inline uint16_t CeimGS_WaterWord(uint16_t word, CeimGSWaterColors colors,
    unsigned worldPixelX, unsigned worldY, unsigned frame)
{
    if (!colors.valid)
        return word;

    uint16_t out = word;
    const unsigned phase = (frame / 2u) & 3u;

    for (unsigned i = 0u; i < 4u; ++i)
    {
        const unsigned shift = (i / 2u) * 8u + (i % 2u == 0u ? 4u : 0u);
        const unsigned original = (word >> shift) & 15u;

        if (original != colors.highlight &&
            !(colors.greenValid && original == colors.dim))
            continue;

        const unsigned x = worldPixelX + i;
        const unsigned stagger = (x ^ (x >> 2u) ^ (x >> 5u)) & 3u;
        const unsigned wave = (worldY / 2u + stagger + 4u - phase) & 3u;

        if (original == colors.highlight)
        {
            if (wave < 2u)
                out = (uint16_t)((out & ~(15u << shift)) | (colors.dim << shift));
        }
        else if (CeimGS_WaterGreenSample(x, worldY) && ((wave + 1u) & 3u) < 2u)
        {
            out = (uint16_t)((out & ~(15u << shift)) | (colors.greenDim << shift));
        }
    }

    return out;
}

#endif
