/*
 CeimGS - Chimera terrain interaction

 Terrain probes and movement constraints for the resident actor.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_chimera_terrain_runtime.h"

RastanChimeraTerrainStep Rastan_ChimeraAdvanceWithTerrain(
    RastanDcbView *chimera,
    const RastanTerrainProbeOps *groundOps,
    const RastanTerrainMemory *memory)
{
    if (chimera == 0 || chimera->type != 0x26u)
        return RAST_CHIMERA_TERRAIN_NOT_USED;

    switch (chimera->action1)
    {
    case RAST_CHIMERA_FIREBALL_ATTACK:
        return RAST_CHIMERA_TERRAIN_NOT_USED;

    case RAST_CHIMERA_GROUND_MOVE: {
        RastanGroundClassResult g;

        if (groundOps == 0)
            return RAST_CHIMERA_TERRAIN_NOT_USED;

        g = Rastan_ResidentGroundClassify(chimera, groundOps);

        Rastan_ChimeraApplyGroundQuery(
            chimera,
            (RastanChimeraGroundQueryResult)g.a,
            g.y);

        return RAST_CHIMERA_TERRAIN_GROUND_CLASSIFIED;
    }

    case RAST_CHIMERA_LEAP_RISE:
        Rastan_ChimeraAdvanceLeapRise(chimera);
        return RAST_CHIMERA_TERRAIN_LOCAL_MOTION_ONLY;

    case RAST_CHIMERA_LEAP_FALL:
        Rastan_ChimeraAdvanceLeapFall(chimera);
        return RAST_CHIMERA_TERRAIN_LOCAL_MOTION_ONLY;

    case RAST_CHIMERA_LEDGE_FALL_START:
        Rastan_ChimeraAdvanceLedgeStart(chimera);
        return RAST_CHIMERA_TERRAIN_LOCAL_MOTION_ONLY;

    case RAST_CHIMERA_LEDGE_FALL_CONTINUE: {
        RastanResidentLandingProbe landing;

        if (memory == 0)
            return RAST_CHIMERA_TERRAIN_NOT_USED;

        landing = Rastan_ResidentLanding368C(chimera, memory);

        Rastan_ChimeraAdvanceLedgeContinue(
            chimera,
            landing.terrain.carrySet,
            landing.rawDp0E);

        return RAST_CHIMERA_TERRAIN_LANDING_PROBED;
    }

    case RAST_CHIMERA_STEP_UP:
        Rastan_ChimeraAdvanceStepUp(chimera);
        return RAST_CHIMERA_TERRAIN_LOCAL_MOTION_ONLY;

    case RAST_CHIMERA_STEP_SETTLE:
        Rastan_ChimeraAdvanceStepSettle(chimera);
        return RAST_CHIMERA_TERRAIN_LOCAL_MOTION_ONLY;

    default:
        return RAST_CHIMERA_TERRAIN_NOT_USED;
    }
}
