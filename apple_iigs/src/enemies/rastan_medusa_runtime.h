/*
 CeimGS - Medusa runtime interface

 Types and declarations for medusa runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_MEDUSA_RUNTIME_H
#define RASTAN_MEDUSA_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"

typedef enum RastanMedusaAction1
{
    RAST_MEDUSA_COMBAT_DRAW = 0x00,
    RAST_MEDUSA_GROUND_MOVE = 0x02
} RastanMedusaAction1;

typedef enum RastanMedusaHitOutcome
{
    RAST_MEDUSA_HIT_NONE = 0,
    RAST_MEDUSA_HIT_SURVIVED,
    RAST_MEDUSA_HIT_KILLED,
    RAST_MEDUSA_HIT_OFFSCREEN_CLEANUP
} RastanMedusaHitOutcome;

typedef struct RastanMedusaProbeWork
{
    int16_t anchorX;
    int16_t anchorY;
    uint16_t face;
    int16_t raw50;
    int16_t raw52;
    int16_t raw54;
    int16_t raw56;
} RastanMedusaProbeWork;

typedef struct RastanMedusaAttackStep
{
    uint16_t compositeSelector;
    bool attackActive;
    bool spawnGas;
} RastanMedusaAttackStep;

typedef enum RastanMedusaGasAction1
{
    RAST_MEDUSA_GAS_LEFT  = 0x00,
    RAST_MEDUSA_GAS_RIGHT = 0x02
} RastanMedusaGasAction1;

typedef enum RastanMedusaGasCollisionOutcome
{
    RAST_MEDUSA_GAS_COLLISION_CONTINUE = 0,
    RAST_MEDUSA_GAS_COLLISION_TO_IMPACT
} RastanMedusaGasCollisionOutcome;

typedef struct RastanMedusaGasStep
{
    uint16_t shape;
    bool convertToImpact;
} RastanMedusaGasStep;

enum
{
    RAST_MEDUSA_TYPE = 0x2C,
    RAST_MEDUSA_LIFE = 6,
    RAST_MEDUSA_SCORE_UNITS = 7,
    RAST_MEDUSA_HANDLER_ADDR = 0xEC49,
    RAST_MEDUSA_CONSTRUCTOR_ADDR = 0xEC00,

    RAST_MEDUSA_GAS_TYPE = 0x3E,
    RAST_MEDUSA_GAS_HANDLER_ADDR = 0xEF43,
    RAST_MEDUSA_GAS_RAW_CLASS_FIELD = 12,
    RAST_MEDUSA_GAS_TIMER = 0x7FFF
};

RastanDcbIndex Rastan_MedusaConstruct(
    int16_t spawnX, int16_t incomingY, int16_t playerX);

uint16_t Rastan_MedusaHandlerAddress(uint16_t action1);
RastanMedusaProbeWork Rastan_MedusaBuildProbeWork(
    const RastanDcbView *medusa);

/* Raw $A2C9 result: exactly A==1 advances; every other value reverses. */
void Rastan_MedusaApplyGroundProbe(
    RastanDcbView *medusa, uint16_t rawProbeA);

uint16_t Rastan_MedusaAdvanceTravelFrame(RastanDcbView *medusa);

bool Rastan_MedusaTryBeginAttack(
    RastanDcbView *medusa,
    int16_t playerX, int16_t playerY,
    uint16_t rngWord);

RastanMedusaAttackStep Rastan_MedusaAdvanceAttack(
    RastanDcbView *medusa,
    uint16_t completionRngWord);

RastanDcbIndex Rastan_MedusaSpawnGas(const RastanDcbView *medusa);

RastanMedusaHitOutcome Rastan_MedusaApplyBodyHit(
    RastanDcbView *medusa,
    int16_t playerX, int16_t playerY,
    uint16_t collisionReturn);

RastanMedusaGasCollisionOutcome Rastan_MedusaGasClassifyCollision(
    uint16_t collisionReturn,
    uint16_t playerWeaponSelector);

RastanMedusaGasStep Rastan_MedusaGasAdvance(
    RastanDcbView *gas,
    bool movementHelperNonzero);

#endif
