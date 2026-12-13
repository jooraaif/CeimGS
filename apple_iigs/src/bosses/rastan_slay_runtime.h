/*
 CeimGS - Slay runtime interface

 Types and declarations for slay runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SLAY_RUNTIME_H
#define RASTAN_SLAY_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_slay.h"

typedef struct RastanSlayOrb
{
    int16_t x;
    int16_t y;
    bool active;
} RastanSlayOrb;

typedef struct RastanSlayOrbSystem
{
    int16_t timer[SLAY_ORB_CHANNELS];
    RastanSlayOrb orb[SLAY_ORB_CHANNELS][SLAY_ORBS_PER_CHANNEL];
    uint16_t shapePhase;
} RastanSlayOrbSystem;


typedef struct RastanSlaySwoopTarget
{
    int16_t x;
    int16_t y;
} RastanSlaySwoopTarget;

typedef enum RastanSlayStateUpdate
{
    SLAY_STATE_CONTINUE = 0,
    SLAY_STATE_TRANSITION
} RastanSlayStateUpdate;

typedef enum RastanSlayHitOutcome
{
    SLAY_HIT_NONE = 0,
    SLAY_HIT_SURVIVED,
    SLAY_HIT_KILLED
} RastanSlayHitOutcome;

typedef enum RastanSlaySwordChoice
{
    SLAY_SWORD_NONE = 0,
    SLAY_SWORD_GROUND_BASE,
    SLAY_SWORD_AIR_BASE
} RastanSlaySwordChoice;

enum
{
    RAST_SLAY_CONSTRUCTOR_ADDR = 0xEC38,
    RAST_SLAY_MAIN_HANDLER_ADDR = 0xEC85,
    RAST_SLAY_ACTION1_TABLE_ADDR = 0xEC91,
    RAST_SLAY_SWORD_SELECTOR_ADDR = 0xF185,
    RAST_SLAY_ORB_SYSTEM_ADDR = 0xF41F
};

RastanDcbIndex Rastan_SlayConstruct(
    int16_t spawnX,
    int16_t incomingY);

uint16_t Rastan_SlayHandlerAddress(uint16_t action1);

void Rastan_SlayInitOrbs(RastanSlayOrbSystem *orbs);


void Rastan_SlayAdvanceAscend6(RastanDcbView *slay);
void Rastan_SlayAdvanceDescend6(RastanDcbView *slay);
void Rastan_SlayAdvanceStrongAscent8(RastanDcbView *slay);

void Rastan_SlayApplyFallGround(
    RastanDcbView *slay,
    bool groundCarrySet,
    int16_t rawDp0E);

RastanSlayStateUpdate Rastan_SlayAdvanceIntro(
    RastanDcbView *slay,
    RastanSlayOrbSystem *orbs,
    const uint16_t rngWord[SLAY_ORB_CHANNELS],
    uint16_t *shapeOut);

uint16_t Rastan_SlayAdvanceTakeoff(RastanDcbView *slay);

uint16_t Rastan_SlayAdvanceClimb(
    RastanDcbView *slay,
    uint16_t rngWord);

RastanSlayStateUpdate Rastan_SlayAdvanceHover(
    RastanDcbView *slay,
    RastanSlaySwoopTarget *target,
    int16_t playerX,
    int16_t playerY);

RastanSlayStateUpdate Rastan_SlayAdvanceSwoop(
    RastanDcbView *slay,
    int16_t playerX,
    int16_t playerY);

RastanSlayHitOutcome Rastan_SlayApplyAcceptedDamage(
    RastanDcbView *slay,
    uint16_t collisionReturn);

uint16_t Rastan_SlayKillScoreUnits(void);



RastanSlaySwordChoice Rastan_SlayChooseSword(
    int16_t dx,
    int16_t dy,
    uint16_t rngWord);

void Rastan_SlayBeginSword(
    RastanDcbView *slay,
    RastanSlaySwordChoice choice);

bool Rastan_SlayAdvanceSword(RastanDcbView *slay);
bool Rastan_SlaySwordCollisionActive(const RastanDcbView *slay);

void Rastan_SlayTickOrbTimers(
    RastanSlayOrbSystem *orbs,
    const uint16_t rngWord[SLAY_ORB_CHANNELS]);

void Rastan_SlayAdvanceOrbs(RastanSlayOrbSystem *orbs);

uint16_t Rastan_SlayOrbShape(const RastanSlayOrbSystem *orbs);

#endif

