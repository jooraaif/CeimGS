/*
 CeimGS - Resident ground terrain

 Shared ground movement classification and terrain probing.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_resident_ground_terrain.h"

static int16_t raw52_for_type(RastanDcbType type)
{
    /*
     * Direct shipping helper records:
     *
     *   $A1E7  type $02: raw52 = +20
     *   $A857  type $1E: raw52 = +24
     *   $B5CD  type $20: raw52 = +20
     *   $AD4B  type $26: raw52 = +20
     */
    return (type == 0x1Eu) ? 24 : 20;
}

RastanTerrainProbeSetup Rastan_ResidentGroundProbeSetup(
    const RastanDcbView *actor)
{
    RastanTerrainProbeSetup setup = {0, 0, 0, 0, 0, 0};
    int16_t vx;

    if (actor == 0)
        return setup;

    vx = (int16_t)actor->xtra1;

    setup.anchorX =
        (int16_t)(actor->x + ((vx < 0) ? -8 : +8));
    setup.anchorY = actor->y;

    setup.raw50 = -15;
    setup.raw52 = raw52_for_type(actor->type);
    setup.raw54 = -2;
    setup.raw56 = +3;

    return setup;
}

RastanGroundClassResult Rastan_ResidentGroundClassify(
    const RastanDcbView *actor,
    const RastanTerrainProbeOps *ops)
{
    RastanGroundClassResult out = {0, 0};
    RastanTerrainProbeSetup setup;

    if (actor == 0 || ops == 0)
        return out;

    setup = Rastan_ResidentGroundProbeSetup(actor);

    return Rastan_ClassifyGroundA2C9(
        Rastan_GroundSelectorFromXtra1(actor->xtra1),
        &setup,
        ops);
}

RastanResidentLandingProbe Rastan_ResidentLanding368C(
    const RastanDcbView *actor,
    const RastanTerrainMemory *memory)
{
    RastanResidentLandingProbe out;
    RastanTerrainProbeSetup setup;

    out.terrain.word = 0;
    out.terrain.carrySet = false;
    out.rawDp0E = 0;

    if (actor == 0)
        return out;

    setup = Rastan_ResidentGroundProbeSetup(actor);

    out.rawDp0E = setup.raw52;
    out.terrain = Rastan_TerrainPrimitive368C(
        &setup, 0, 0, memory);

    return out;
}
