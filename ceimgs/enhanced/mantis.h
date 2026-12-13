/*
 CeimGS - Enhanced Mantis interface

 Personality state and ranged attack policy interfaces.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_ENHANCED_MANTIS_H
#define CEIMGS_ENHANCED_MANTIS_H

#include "winged_man.h"
#include "enemies/rastan_many_armed_bug_scheduler.h"

/* Reuse the five-way allocator, with family-local meanings:
 * Pursuer=Traditionalist, Ambusher=Trickster, Interceptor=Interceptor,
 * Opportunist=Skirmisher, Impatient=Marksman. */
typedef CeimGSWingedManActor CeimGSMantisActor;

void CeimGS_MantisObserve(CeimGSMantisActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer);
void CeimGS_MantisSteer(CeimGSMantisActor *actor, RastanDcbView *bug,
    const RastanDcbView *player, uint16_t cameraX, int16_t playerDx,
    const RastanTerrainProbeOps *terrain);
bool CeimGS_MantisAdmitAttack(CeimGSMantisActor *actor, const RastanDcbView *bug,
    const RastanDcbView *player, uint16_t nativeRoll, uint32_t seed,
    RastanDcbIndex dcb, int16_t playerDx);
void CeimGS_MantisAttackCompleted(CeimGSMantisActor *actor,
    const RastanDcbView *before, const RastanDcbView *after);

#endif
