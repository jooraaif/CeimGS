/*
 CeimGS - Enhanced Kemmler interface

 Per-actor personality state and firing, retreat and recovery interfaces.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_ENHANCED_KEMMLER_H
#define CEIMGS_ENHANCED_KEMMLER_H

#include "winged_man.h"
#include "enemies/rastan_chimera_scheduler.h"

enum
{
    CEIMGS_KEMMLER_WALK_TICKS = 16
};

typedef struct CeimGSKemmlerActor
{
    uint16_t frame, timer;
    unsigned valid, evasive, fired, pending, walkTicks;
} CeimGSKemmlerActor;

void CeimGS_KemmlerObserve(CeimGSKemmlerActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer);
void CeimGS_KemmlerPrepare(CeimGSKemmlerActor *actor, RastanDcbView *v,
    const RastanDcbView *player, uint16_t cameraX, const RastanTerrainProbeOps *terrain);
bool CeimGS_KemmlerAllowAttack(const CeimGSKemmlerActor *actor);
void CeimGS_KemmlerFired(CeimGSKemmlerActor *actor);
void CeimGS_KemmlerAfterStep(CeimGSKemmlerActor *actor,
    const RastanDcbView *before, const RastanDcbView *after);

#endif
