/*
 CeimGS - Graton runtime interface

 Types and declarations for graton runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_GRATON_RUNTIME_H
#define RASTAN_GRATON_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_graton.h"

typedef struct RastanGratonKnife
{
    int16_t x;
    int16_t y;
    bool active;
} RastanGratonKnife;

typedef struct RastanGratonKnifeWarningDraw
{
    int16_t x;
    int16_t y;
    uint16_t shape;
} RastanGratonKnifeWarningDraw;

typedef struct RastanGratonKnifeSystem
{
    int16_t countdown; /* shipping private EC00: -1 intro-disabled, 100 periodic */
    int16_t centerX;   /* private EC02 */
    int16_t warningY;  /* private EC04 */
    RastanGratonKnife knife[GRATON_KNIFE_COUNT];
} RastanGratonKnifeSystem;

typedef enum RastanGratonAttackChoice
{
    GRATON_CHOICE_NONE = 0,
    GRATON_CHOICE_THRUST,
    GRATON_CHOICE_LONG_CYCLE
} RastanGratonAttackChoice;

typedef enum RastanGratonHitOutcome
{
    GRATON_HIT_NONE = 0,
    GRATON_HIT_SURVIVED,
    GRATON_HIT_KILLED
} RastanGratonHitOutcome;

typedef enum RastanGratonIntroUpdate
{
    GRATON_INTRO_HOLD = 0,
    GRATON_INTRO_DRAW,
    GRATON_INTRO_FINISHED
} RastanGratonIntroUpdate;

typedef enum RastanGratonKnifePhase
{
    GRATON_KNIVES_DISABLED = 0,
    GRATON_KNIVES_WARNING,
    GRATON_KNIVES_ACTIVE,
    GRATON_KNIVES_RESET
} RastanGratonKnifePhase;

enum
{
    RAST_GRATON_CONSTRUCTOR_ADDR = 0xEC1A,
    RAST_GRATON_MAIN_HANDLER_ADDR = 0xEC57,
    RAST_GRATON_ATTACK_SELECTOR_ADDR = 0xEFA9,
    RAST_GRATON_THRUST_ADDR = 0xEF17,
    RAST_GRATON_KNIFE_SYSTEM_ADDR = 0xF380
};

RastanDcbIndex Rastan_GratonConstruct(
    int16_t spawnX,
    int16_t incomingY);

void Rastan_GratonInitKnives(RastanGratonKnifeSystem *knives);

RastanGratonAttackChoice Rastan_GratonChooseAttack(
    int16_t dx,
    int16_t dy,
    uint16_t closeRangeRandom,
    uint16_t longCycleRandom);

void Rastan_GratonBeginAttack(
    RastanDcbView *graton,
    RastanGratonAttackChoice choice);

bool Rastan_GratonAdvanceThrust(RastanDcbView *graton);
uint16_t Rastan_GratonThrustDescriptorIndex(uint16_t step);

bool Rastan_GratonAdvanceLongCycle(RastanDcbView *graton);
uint16_t Rastan_GratonLongCycleSelector(const RastanDcbView *graton);

RastanGratonIntroUpdate Rastan_GratonAdvanceIntro(
    RastanDcbView *graton,
    RastanGratonKnifeSystem *knives,
    int16_t screenX,
    uint16_t *shapeOut);

RastanGratonHitOutcome Rastan_GratonApplyAcceptedDamage(
    RastanDcbView *graton,
    uint16_t collisionReturn);

uint16_t Rastan_GratonKillScoreUnits(void);

void Rastan_GratonAdvanceHopUp(RastanDcbView *graton);
void Rastan_GratonAdvanceHopDown(RastanDcbView *graton);
void Rastan_GratonAdvanceLeapUp(RastanDcbView *graton);

void Rastan_GratonApplyFallGround(
    RastanDcbView *graton,
    bool groundCarrySet,
    int16_t rawDp0E);

/* Shared original warning tracking arithmetic ($F3AB). */
void Rastan_GratonTrackKnifeWarning(
    RastanGratonKnifeSystem *knives, int16_t screenX, int16_t rawDp70);

RastanGratonKnifePhase Rastan_GratonTickKnives(
    RastanGratonKnifeSystem *knives,
    int16_t screenX,
    int16_t rawDp70);

void Rastan_GratonBuildWarningDraws(
    RastanGratonKnifeSystem *knives,
    const uint16_t rngWord[GRATON_KNIFE_COUNT],
    RastanGratonKnifeWarningDraw out[GRATON_KNIFE_COUNT]);

void Rastan_GratonActivateKnifeSlots(
    RastanGratonKnifeSystem *knives);

uint16_t Rastan_GratonKnifeShapeForSlot(
    const RastanGratonKnifeSystem *knives,
    int16_t screenX,
    uint16_t slot);

int16_t Rastan_GratonKnifeDxForSlot(
    const RastanGratonKnifeSystem *knives,
    int16_t screenX,
    uint16_t slot);

#endif
