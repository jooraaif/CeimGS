/*
 CeimGS - Enhanced flying enemy interface

 Winged Man and Harpie tactics, wing animation and shared personality state.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_ENHANCED_WINGED_MAN_H
#define CEIMGS_ENHANCED_WINGED_MAN_H

#include <stdint.h>
#include "gameplay.h"
#include "enemies/rastan_pursuit_flyer_scheduler.h"

/* Shared enhanced flap phase for Winged Man and Harpie. Select only
 * the second multipart list, never the native body/weapon attack list. */
uint16_t CeimGS_WingedManWingSelector(CeimGSGameplayMode mode, uint16_t attack,
    uint16_t frame, uint16_t dcb);

typedef enum CeimGSWingedManTactic
{
    CEIMGS_WING_PURSUER = 0,
    CEIMGS_WING_AMBUSHER,
    CEIMGS_WING_INTERCEPTOR,
    CEIMGS_WING_OPPORTUNIST,
    CEIMGS_WING_IMPATIENT,
    CEIMGS_WING_TACTIC_COUNT
} CeimGSWingedManTactic;

typedef struct CeimGSWingedManPlan
{
    CeimGSWingedManTactic tactic;
    unsigned tick;
} CeimGSWingedManPlan;

/* Independent counter-based tactical randomness; no original RNG draws. */
uint32_t CeimGS_WingedManSeed(uint16_t mmss, uint16_t yyhh, uint16_t mmdd, uint16_t weekday);
CeimGSWingedManPlan CeimGS_WingedManPlanForFrame(uint32_t seed, uint16_t frame, RastanDcbIndex dcb);

enum
{
    CEIMGS_WING_ACTOR_SLOTS = 60
};

typedef struct CeimGSWingedManActor
{
    CeimGSWingedManTactic tactic;
    uint16_t frame, timer;
    unsigned valid, age, approaches, retreat, enteredView;
    unsigned postAttackJump, postAttackJumpCooldown; /* Ground-only manoeuvre state. */
    unsigned earlyAttackTried; /* Interceptor approach latch. */
    unsigned cliffFlight, cliffAttackStep; /* Green Pursuer motion and sword pose. */
} CeimGSWingedManActor;

/* Common five-personality allocation, also used by the ground controller.
 * Separate arrays and type filtering prevent cross-family reservations. */
void CeimGS_EnemyPersonalityObserve(CeimGSWingedManActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer, RastanDcbType type);

/* Allocate a distinct personality among live peers when possible.
 * Preserve existing personalities unless an overcrowded group can become
 * distinct again; observe the native slot lifetime on each dispatch. */
void CeimGS_WingedManObserve(CeimGSWingedManActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer);
/* Large pursuit flyer ($50), separate family-local assignment. */
void CeimGS_HarpieObserve(CeimGSWingedManActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer);
/* Steering modifies only native-compatible motion state. The original
 * scheduler owns collision, movement and the complete accepted attack. */
int16_t CeimGS_WingedManSteer(CeimGSWingedManActor *actor, RastanDcbView *flyer,
    const RastanDcbView *player, uint16_t cameraX, uint16_t cameraY, int16_t playerDx);
bool CeimGS_WingedManAllowAttack(const CeimGSWingedManActor *actor,
    const RastanDcbView *flyer, const RastanDcbView *player);
bool CeimGS_WingedManAdmitAttack(CeimGSWingedManActor *actor,
    const RastanDcbView *flyer, const RastanDcbView *player);

#endif
