/*
 CeimGS - Enhanced ground enemy interface

 Personality state, steering, attack decisions and native leap integration.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_ENHANCED_GROUND_WARRIOR_H
#define CEIMGS_ENHANCED_GROUND_WARRIOR_H

#include "winged_man.h"
#include "enemies/rastan_resident_ground_warriors_runtime.h"
#include "enemies/rastan_dcbskel_enemies.h"
#include "mechanics/rastan_resident_ground_terrain.h"

/* Reuse the accepted five-slot persona and lifetime mechanism. The fifth
 * slot (Winged Man Impatient) means Berserker for the Green Warrior. */
typedef CeimGSWingedManActor CeimGSGroundWarriorActor;

void CeimGS_GroundWarriorObserve(CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer);
/* Separate family-local allocation, using the same ground tactics. */
void CeimGS_SwordWarriorObserve(CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer);
void CeimGS_SkeletonObserve(CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer);
void CeimGS_SerpentObserve(CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer);
void CeimGS_GoatObserve(CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer);
void CeimGS_GroundWarriorSteer(CeimGSGroundWarriorActor *actor, RastanDcbView *warrior,
    const RastanDcbView *player, uint16_t cameraX, int16_t playerDx);
bool CeimGS_GroundWarriorAdmitAttack(CeimGSGroundWarriorActor *actor,
    const RastanDcbView *warrior, const RastanDcbView *player);

/* Interceptor only: one 50/50 anticipatory swing per approach. */
bool CeimGS_GroundWarriorTryEarlyAttack(CeimGSGroundWarriorActor *actor,
    const RastanDcbView *warrior, const RastanDcbView *player, uint32_t seed, RastanDcbIndex dcb);

/* Optional post-attack retreat leap, rearmed after 60 native updates
 * (roughly three seconds at the accepted 20 updates/s game cadence). */
enum
{
    CEIMGS_GREEN_RETREAT_JUMP_COOLDOWN = 60u
};

void CeimGS_GroundWarriorAttackCompleted(CeimGSGroundWarriorActor *actor,
    const RastanDcbView *before, const RastanDcbView *after);
bool CeimGS_GroundWarriorTryRetreatJump(CeimGSGroundWarriorActor *actor,
    RastanDcbView *warrior, const RastanDcbView *player, uint16_t cameraX,
    const RastanTerrainProbeOps *terrain);

/* Fearless Pursuer: launch a native rise over a ledge toward a lower player. */
bool CeimGS_GroundWarriorTryCliffPursuit(CeimGSGroundWarriorActor *actor,
    RastanDcbView *warrior, const RastanDcbView *player, const RastanTerrainProbeOps *terrain);

uint16_t CeimGS_GroundWarriorCliffAttack(CeimGSGroundWarriorActor *actor,
    RastanDcbView *warrior, const RastanDcbView *player);
void CeimGS_GroundWarriorCliffFinished(CeimGSGroundWarriorActor *actor, const RastanDcbView *warrior);
bool CeimGS_GroundWarriorReconcileCliffRise(const CeimGSGroundWarriorActor *actor, RastanDcbView *warrior);

#endif
