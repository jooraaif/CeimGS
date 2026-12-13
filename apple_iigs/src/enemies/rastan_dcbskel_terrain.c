/*
 CeimGS - DCBSKEL terrain interaction

 Terrain checks and ground movement support for the shared enemy family.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbskel_terrain.h"
RastanTerrainProbeSetup Rastan_GoatTerrainSetup(const RastanDcbView *v)
{
    RastanGoatWorkF637 w = Rastan_GoatBuildWorkF637(v);
    RastanTerrainProbeSetup s;
    s.anchorX = w.anchorX;
    s.anchorY = w.anchorY;
    s.raw50 = w.raw50;
    s.raw52 = w.raw52;
    s.raw54 = w.raw54;
    s.raw56 = w.raw56;
    return s;
}

RastanTerrainProbeSetup Rastan_SkeletonTerrainSetup(const RastanDcbView *v)
{
    RastanTerrainProbeSetup s = {0, 0, 0, 0, 0, 0};
    int16_t vx = (int16_t)v->xtra1;
    s.anchorX = (int16_t)(v->x + (vx < 0 ? -8 : 8));
    s.anchorY = v->y;
    s.raw50 = -15;
    s.raw52 = 26;
    s.raw54 = -2;
    s.raw56 = 3;
    return s;
}

RastanGroundClassResult Rastan_DcbskelClassifyGround(
    const RastanDcbView *v,
    const RastanTerrainProbeSetup *s,
    const RastanTerrainMemory *m)
{
    RastanTerrainPrimitiveOpsContext c;
    c.memory = *m;
    RastanTerrainProbeOps ops = Rastan_TerrainPrimitiveProbeOps(&c);
    return Rastan_ClassifyGroundA2C9((uint16_t)(v->xtra1 ^ 0x8000u), s, &ops);
}

RastanTerrain368CResult Rastan_DcbskelLandingProbe(
    const RastanTerrainProbeSetup *s,
    const RastanTerrainMemory *m)
{
    return Rastan_TerrainPrimitive368C(s, 0, 0, m);
}
