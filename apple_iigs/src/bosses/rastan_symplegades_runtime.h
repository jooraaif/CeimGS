/*
 CeimGS - Symplegades runtime interface

 Types and declarations for symplegades runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SYMPLEGADES_RUNTIME_H
#define RASTAN_SYMPLEGADES_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_symplegades.h"

typedef struct RastanSymBolt
{
    int16_t x;
    int16_t y;
    bool active;
} RastanSymBolt;

typedef struct RastanSymBoltState
{
    RastanSymBolt bolt[RAST_SYMPLEGADES_BOLT_COUNT];
    uint16_t activeTicks;
    uint16_t faceAtSpawn; /* $EFD9 patches the retained bolt-velocity table */
} RastanSymBoltState;


typedef struct RastanSymRenderPlan
{
    uint16_t shape[4];
    uint16_t count;
} RastanSymRenderPlan;

typedef enum RastanSymRoamGroundResult
{
    RAST_SYM_ROAM_REVERSE = 0,
    RAST_SYM_ROAM_ADVANCE = 1
} RastanSymRoamGroundResult;

typedef struct RastanSymRawWork
{
    int16_t baseX;
    int16_t baseY;
    int16_t word04;
    int16_t word06;
    int16_t word08;
    int16_t word0A;
    uint16_t damage;
    uint16_t secondary;
} RastanSymRawWork;

typedef enum RastanSymCycleEvent
{
    RAST_SYM_CYCLE_NONE = 0,
    RAST_SYM_CYCLE_CAST_STARTED,
    RAST_SYM_CYCLE_VOLLEY_ACTIVE,
    RAST_SYM_CYCLE_VOLLEY_ENDED
} RastanSymCycleEvent;

typedef enum RastanSymIntroUpdate
{
    RAST_SYM_INTRO_HOLD = 0,
    RAST_SYM_INTRO_DRAW_FRAME,
    RAST_SYM_INTRO_ENTER_FALL
} RastanSymIntroUpdate;

typedef enum RastanSymTeleportUpdate
{
    RAST_SYM_TELEPORT_CONTINUE_HIDDEN = 0,
    RAST_SYM_TELEPORT_CONTINUE_VISIBLE,
    RAST_SYM_TELEPORT_FINISHED
} RastanSymTeleportUpdate;

typedef enum RastanSymBodyHitOutcome
{
    RAST_SYM_BODY_HIT_NONE = 0,
    RAST_SYM_BODY_HIT_SURVIVED,
    RAST_SYM_BODY_HIT_KILLED
} RastanSymBodyHitOutcome;

enum
{
    RAST_SYM_CONSTRUCTOR_ADDR = 0xEC16,
    RAST_SYM_DISPATCH_ADDR = 0xEC50,
    RAST_SYM_STATE_TABLE_ADDR = 0xEC5C,
    RAST_SYM_ROAM_ADDR = 0xEC66,
    RAST_SYM_CAST_ADDR = 0xECCF,
    RAST_SYM_INTRO_ADDR = 0xED02,
    RAST_SYM_FALL_ADDR = 0xED54,
    RAST_SYM_TELEPORT_ADDR = 0xED94,
    RAST_SYM_BODY_WORK_ADDR = 0xEF24,
    RAST_SYM_BOLT_CYCLE_ADDR = 0xEF87,
    RAST_SYM_BOLT_UPDATE_ADDR = 0xF005,
    RAST_SYM_TELEPORT_TRIGGER_ADDR = 0xF0A4
};

RastanDcbIndex Rastan_SymplegadesConstruct(
    int16_t spawnX,
    int16_t incomingY);

uint16_t Rastan_SymplegadesHandlerAddress(uint16_t action1);


void Rastan_SymplegadesApplyRoamGroundResult(
    RastanDcbView *boss,
    RastanSymRoamGroundResult result);

uint16_t Rastan_SymplegadesAdvanceRoamFrame(RastanDcbView *boss);

void Rastan_SymplegadesUpdateFacingEF34(
    RastanDcbView *boss,
    int16_t playerX,
    bool rngOneIn32);

RastanSymRenderPlan Rastan_SymplegadesBuildRenderPlan(
    uint16_t selectorByteOffset,
    uint16_t face);

uint16_t Rastan_SymplegadesTeleportRenderSelector(
    const RastanDcbView *boss);

uint16_t Rastan_SymplegadesBoltShape(uint16_t frameCounter);

void Rastan_SymplegadesApplyBoltCollision(
    RastanSymBolt *bolt,
    uint16_t collisionReturn);

RastanSymCycleEvent Rastan_SymplegadesTickCycle(
    RastanDcbView *boss,
    RastanSymBoltState *bolts);

void Rastan_SymplegadesAdvanceBolts(
    const RastanDcbView *boss,
    RastanSymBoltState *bolts);

bool Rastan_SymplegadesTryBeginTeleport(
    RastanDcbView *boss,
    int16_t playerX,
    uint16_t playerAction1);

RastanSymTeleportUpdate Rastan_SymplegadesAdvanceTeleport(
    RastanDcbView *boss,
    int16_t playerX,
    uint16_t frameCounter);

bool Rastan_SymplegadesAdvanceCast(RastanDcbView *boss);
uint16_t Rastan_SymplegadesCastSelector(const RastanDcbView *boss);

RastanSymIntroUpdate Rastan_SymplegadesAdvanceIntro(
    RastanDcbView *boss,
    uint16_t *shapeOut);

void Rastan_SymplegadesApplyFallGround(
    RastanDcbView *boss,
    bool groundCarrySet,
    int16_t rawDp0E);

RastanSymRawWork Rastan_SymplegadesBuildBodyWork(
    const RastanDcbView *boss);

RastanSymRawWork Rastan_SymplegadesBuildBoltWork(
    const RastanSymBolt *bolt);

RastanSymBodyHitOutcome Rastan_SymplegadesApplyAcceptedDamage(
    RastanDcbView *boss,
    uint16_t collisionReturn);

uint16_t Rastan_SymplegadesKillScoreUnits(void);

#endif

