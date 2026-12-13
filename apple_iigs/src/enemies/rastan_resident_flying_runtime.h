/*
 CeimGS - Resident flying enemy runtime interface

 Types and declarations for resident flying enemy runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RESIDENT_FLYING_RUNTIME_H
#define RASTAN_RESIDENT_FLYING_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_resident_flying_enemies.h"

typedef enum RastanPursuitFlyerKind
{
    RAST_PURSUIT_FLYER_WINGED_MAN = 0,
    RAST_PURSUIT_FLYER_BAT
} RastanPursuitFlyerKind;

typedef enum RastanPursuitHitOutcome
{
    RAST_PURSUIT_HIT_NONE = 0,
    RAST_PURSUIT_HIT_SURVIVED,
    RAST_PURSUIT_HIT_KILLED
} RastanPursuitHitOutcome;

typedef struct RastanPestMotion
{
    int16_t vx;          /* shipping raw $3151 */
    int16_t vy;          /* shipping raw $31C9 */
    uint16_t phaseTicks; /* shipping raw $2CA1 */
} RastanPestMotion;


typedef enum RastanPestReseedPolicy
{
    RAST_PEST_RESEED_BOUNDS = 0,
    RAST_PEST_RESEED_PLAYER,
    RAST_PEST_RESEED_RANDOM_SIGNS
} RastanPestReseedPolicy;

typedef struct RastanPestReseedContext
{
    int16_t boundX;   /* shipping constructor-supplied raw $2FE9 */
    int16_t boundY;   /* shipping constructor-supplied raw $3061 */
    int16_t playerX;
    int16_t playerY;
} RastanPestReseedContext;

typedef enum RastanPestHitOutcome
{
    RAST_PEST_HIT_NONE = 0,
    RAST_PEST_HIT_CONVERT_TO_IMPACT
} RastanPestHitOutcome;

enum
{
    RAST_WINGED_MAN_CONSTRUCTOR_ADDR = 0xB835,
    RAST_WINGED_MAN_HANDLER_ADDR = 0xB875,
    RAST_WINGED_MAN_BODY_WORK_ADDR = 0xBCEA,
    RAST_WINGED_MAN_HIT_ADDR = 0xBD1D,

    RAST_BAT_CONSTRUCTOR_ADDR = 0xBD7F,
    RAST_BAT_HANDLER_ADDR = 0xBDB3,
    RAST_BAT_BODY_WORK_ADDR = 0xC1E0,
    RAST_BAT_HIT_ADDR = 0xC213,

    RAST_PEST_CONSTRUCTOR_ADDR = 0xC30E,
    RAST_PEST_HANDLER_ADDR = 0xC32D,
    RAST_PEST_ACTIVE_ADDR = 0xC4BE,
    RAST_PEST_HIT_ADDR = 0xC54B
};

RastanDcbIndex Rastan_PursuitFlyerConstruct(
    RastanPursuitFlyerKind kind,
    int16_t spawnX,
    int16_t spawnY,
    int16_t playerX);

/* Native fast motion and post-collision counter are separate boundaries.
 * The combined helper remains available to historical/direct callers. */
void Rastan_PursuitFlyerAdvanceFastMotion(
    RastanDcbView *flyer, int16_t playerY);
void Rastan_PursuitFlyerAdvanceFastCounter(RastanDcbView *flyer);
void Rastan_PursuitFlyerAdvanceFast(
    RastanDcbView *flyer,
    int16_t playerY);

void Rastan_PursuitFlyerAdvanceFine(
    RastanDcbView *flyer,
    int16_t playerY);

uint16_t Rastan_PursuitFlyerAdvanceAnimation(
    RastanDcbView *flyer,
    RastanPursuitFlyerKind kind);

RastanPursuitHitOutcome Rastan_PursuitFlyerApplyDamage(
    RastanDcbView *flyer,
    uint16_t collisionReturn);

uint16_t Rastan_PursuitFlyerKillScoreUnits(void);


uint16_t Rastan_PestVariant18Mask(uint16_t rawDpBA);
uint16_t Rastan_PestRandomSpeedMagnitudeMasked(
    uint16_t rngWord,
    uint16_t rngMask);

RastanPestReseedPolicy Rastan_PestChooseReseedPolicy(
    uint16_t rngWord);

void Rastan_PestApplyReseedPolicy(
    RastanDcbView *pest,
    RastanPestMotion *motion,
    RastanPestReseedPolicy policy,
    const RastanPestReseedContext *ctx,
    uint16_t signRngWord);

uint16_t Rastan_PestRandomSpeedMagnitude(uint16_t rngWord);
uint16_t Rastan_PestRandomPhaseTicks(uint16_t rngWord);

void Rastan_PestEnterActive(
    RastanDcbView *pest,
    RastanPestMotion *motion,
    int16_t vx,
    int16_t vy,
    uint16_t rngWord);

bool Rastan_PestAdvanceActive(
    RastanDcbView *pest,
    RastanPestMotion *motion);

/*
 * Exact $C51C STEP2-linked bound refresh. STEP2 low byte is an even DCB
 * byte-offset; high byte is the expected low byte of the target type.
 * Stale links clear STEP2 and fall back to slot zero without doubling.
 * Only an initially zero low byte doubles the freshly generated magnitudes
 * before target X/Y become XTRA1/2. Full target TYPE is compared to the
 * zero-extended expected type.
 */
void Rastan_PestRefreshLinkedBounds(
    RastanDcbView *pest,
    RastanPestMotion *motion);

uint16_t Rastan_PestShape(
    const RastanDcbView *pest,
    uint16_t variantSelector);

RastanPestHitOutcome Rastan_PestClassifyHit(
    uint16_t collisionReturn);

#endif
