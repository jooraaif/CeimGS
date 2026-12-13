/*
 CeimGS - Medusa collision interface

 Types and declarations for medusa collision.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_MEDUSA_COLLISION_H
#define RASTAN_MEDUSA_COLLISION_H
#include "rastan_medusa_runtime.h"
#include "../mechanics/rastan_collision_runtime.h"

enum
{
    RAST_MEDUSA_BODY_RECORD_ADDR = 0xF03C,
    RAST_MEDUSA_GAS_BODY_RECORD_ADDR = 0xF02A
};

extern const RastanCollisionBodyRecord g_rastanMedusaBodyTemplate;
extern const RastanCollisionBodyRecord g_rastanMedusaGasBodyTemplate;

typedef struct RastanMedusaCollisionOutcome
{
    uint16_t resultWord;
    RastanCollisionActions actions;
    RastanMedusaHitOutcome hit;
} RastanMedusaCollisionOutcome;

typedef struct RastanMedusaGasCollisionResult
{
    uint16_t resultWord;
    RastanCollisionActions actions;
    RastanMedusaGasCollisionOutcome disposition;
} RastanMedusaGasCollisionResult;

RastanMedusaCollisionOutcome Rastan_MedusaEvaluateBodyCollision(
    RastanDcbView *medusa, int16_t playerX, int16_t playerY,
    RastanCollisionInput *input);

RastanMedusaGasCollisionResult Rastan_MedusaGasEvaluateCollision(
    const RastanDcbView *gas, uint16_t playerWeaponSelector,
    RastanCollisionInput *input);
#endif
