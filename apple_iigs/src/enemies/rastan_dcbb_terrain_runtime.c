/*
 CeimGS - Climbing warrior terrain interaction

 Terrain-dependent movement and support checks.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbb_terrain_runtime.h"

enum
{
    ROW_BASE  = 0xE1A000u,
    TILE_BASE = 0x063000u
};

static uint16_t rd(const RastanTerrainMemory *m, uint32_t a)
{
    return (m != 0 && m->readWord24 != 0) ? m->readWord24(a & 0x00FFFFFFu, m->user) : 0u;
}

static uint16_t add16(uint16_t a, int16_t b){return (uint16_t)(a + (uint16_t)b); }
static uint16_t cell_offset(uint16_t x){return (uint16_t)((x & 0xFFF0u) >> 3); }

RastanTerrainProbeSetup Rastan_DcbbBuildGroundProbeF967(
    const RastanDcbView *f)
{
    RastanTerrainProbeSetup s = {0, 0, 0, 0, 0, 0};
    if (f == 0)
        return s;
    s.anchorY = f->y;
    s.anchorX = (int16_t)(f->x + (((int16_t)f->xtra1 < 0) ? -8 : +8));
    s.raw50 = -15;
    s.raw52 = 25;
    s.raw54 = -2;
    s.raw56 = 3;
    return s;
}

RastanTerrainProbeSetup Rastan_DcbbBuildDirectProbeF99A(
    const RastanDcbView *f)
{
    RastanTerrainProbeSetup s = {0, 0, 0, 0, 0, 0};
    if (f == 0)
        return s;
    s.anchorY = f->y;
    s.anchorX = f->x;
    s.raw50 = -15;
    s.raw52 = 25;
    s.raw54 = -3;
    s.raw56 = 3;
    return s;
}

RastanTerrainProbeSetup Rastan_DcbbBuildClearanceProbeFC32(
    const RastanDcbView *f)
{
    RastanTerrainProbeSetup s = {0, 0, 0, 0, 0, 0};
    if (f == 0)
        return s;
    s.anchorY = f->y;
    s.anchorX = f->x;
    s.raw50 = -14;
    s.raw52 = 25;
    s.raw54 = -2;
    s.raw56 = 3;
    return s;
}

int16_t Rastan_DcbbProbe37B1(
    const RastanTerrainProbeSetup *s,
    int16_t inputA,
    const RastanTerrainMemory *m)
{
    /* Compatibility wrapper: exact $37B1 now lives in common terrain code. */
    return Rastan_TerrainProbe37B1(s, inputA, m);
}

uint16_t Rastan_DcbbRopeSampleFC59(
    const RastanTerrainProbeSetup *s,
    const RastanTerrainMemory *m)
{
    uint16_t row, cell0, cell1, addr, t0, t1;

    if (s == 0)
        return 0;

    /* `$FC59`: row from POSY+raw50, no extra -1. */
    row = (uint16_t)(add16((uint16_t)s->anchorY, s->raw50) << 1);

    cell0 = cell_offset(add16((uint16_t)s->anchorX, s->raw54));
    addr = (uint16_t)(cell0 + rd(m, ROW_BASE + row));
    t0 = rd(m, TILE_BASE + addr);

    cell1 = cell_offset(add16((uint16_t)s->anchorX, s->raw56));
    if (cell1 != cell0)
        addr = (uint16_t)(addr + 2u);
    t1 = rd(m, TILE_BASE + addr);

    return (uint16_t)((t0 & t1) & 0x1000u);
}

RastanGroundClassResult Rastan_DcbbClassifyGroundFA63(
    uint16_t selector,
    const RastanTerrainProbeSetup *s,
    const RastanTerrainMemory *m)
{
    RastanTerrain368CResult initial;
    bool neg = ((int16_t)selector < 0);

    RastanGroundClassResult r = {0, 0};
    if (s == 0)
        return r;

    initial = Rastan_TerrainPrimitive368C(s, 0, 0, m);

    if (initial.carrySet)
    {
        uint16_t clear;

        if ((initial.word & 0x1000u) != 0u)
        {
            r.a = 5u;
            return r;
        }

        clear = neg
            ? Rastan_TerrainPrimitive36F9WithX(s, 0, -4, m)
            : Rastan_TerrainPrimitive3750WithX(s, 0, +2, m);
        if (clear != 0u)
        {
            r.a = 1u;
            return r;
        }

        for (uint16_t level = 1; level <= 2; ++level)
        {
            int16_t ys = (int16_t)(-32*(int16_t)level);
            clear = neg
                ? Rastan_TerrainPrimitive36F9WithX(s, ys, -4, m)
                : Rastan_TerrainPrimitive3750WithX(s, ys, +2, m);
            if (clear != 0u)
            {
                r.a = 2u;
                r.y = level;
                return r;
            }
        }
        return r;
    }

    /*
     * Carry-clear rope bit is a direct class-1 return in `$FAE6..$FAEC`.
     */
    if ((initial.word & 0x1000u) != 0u)
    {
        r.a = 1u;
        return r;
    }

    /*
     * `$FAED`: sign matches the released resident `$A343` branch:
     * selector negative -> +16; nonnegative -> -16.
     */
    {
        int16_t xs = neg ? +16 : -16;
        RastanTerrain368CResult side =
            Rastan_TerrainPrimitive368C(s, xs, 0, m);
        if (side.carrySet)
        {
            r.a = 4u;
            return r;
        }
    }

    for (uint16_t level = 1; level <= 2; ++level)
    {
        RastanTerrain368CResult below =
            Rastan_TerrainPrimitive368C(
                s, 0, (int16_t)(32*(int16_t)level), m);
        if (below.carrySet)
        {
            r.a = 3u;
            return r;
        }
    }

    return r;
}

RastanDcbbRopeContinuity Rastan_DcbbRopeContinuityF4CD(
    const RastanDcbView *f,
    const RastanTerrainMemory *m)
{
    RastanTerrainProbeSetup base;
    RastanTerrain368CResult p;
    uint16_t rope;

    if (f == 0)
        return RAST_DCBB_ROPE_REVERSE_CLIMB;

    base = Rastan_DcbbBuildDirectProbeF99A(f);
    rope = Rastan_DcbbRopeSampleFC59(&base, m);

    /* `$F4D3 BEQ $F517`: no current rope -> SEC -> caller reverses climb. */
    if (rope == 0u)
        return RAST_DCBB_ROPE_REVERSE_CLIMB;

    /* First probe at original +16 X,+16 Y. */
    p = Rastan_TerrainPrimitive368C(&base, +16, +16, m);

    if (p.carrySet)
    {
        /* Same shifted X, original Y. Carry clear -> detach right. */
        p = Rastan_TerrainPrimitive368C(&base, +16, 0, m);
        if (!p.carrySet)
            return RAST_DCBB_ROPE_DETACH_RIGHT;
    }

    /* Original -16 X,+16 Y. */
    p = Rastan_TerrainPrimitive368C(&base, -16, +16, m);
    if (!p.carrySet)
        return RAST_DCBB_ROPE_CONTINUE;

    /* Original -16 X,original Y. Carry clear -> detach left. */
    p = Rastan_TerrainPrimitive368C(&base, -16, 0, m);
    if (!p.carrySet)
        return RAST_DCBB_ROPE_DETACH_LEFT;

    return RAST_DCBB_ROPE_CONTINUE;
}

