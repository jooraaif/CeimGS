/*
 CeimGS - Goat Man and Skeleton runtime interface

 Resident actor state, movement and combat declarations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBSKEL_RUNTIME_H
#define RASTAN_DCBSKEL_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"

typedef struct RastanGoatWorkF637
{
    int16_t anchorX;
    int16_t anchorY;
    uint16_t face;
    int16_t raw50;
    int16_t raw52;
    int16_t raw54;
    int16_t raw56;
} RastanGoatWorkF637;


typedef struct RastanGoatRawAttackRecord
{
    int16_t word[6];
} RastanGoatRawAttackRecord;


typedef enum RastanSkeletonSinkUpdate
{
    RAST_SKEL_SINK_CONTINUE = 0,
    RAST_SKEL_SINK_RETURN_TO_GROUND
} RastanSkeletonSinkUpdate;

typedef enum RastanGoatHitOutcome
{
    RAST_GOAT_HIT_NONE = 0,
    RAST_GOAT_HIT_SURVIVED,
    RAST_GOAT_HIT_KILLED,
    RAST_GOAT_HIT_OFFSCREEN_CLEANUP
} RastanGoatHitOutcome;

typedef enum RastanGoatGroundProbeResult
{
    /* Exact control effects observed at caller $F1BB. */
    RAST_GOAT_PROBE_REVERSE_DIRECTION = 0,
    RAST_GOAT_PROBE_ADVANCE_X         = 1,
    RAST_GOAT_PROBE_ENTER_STEP_UP     = 2,
    RAST_GOAT_PROBE_ENTER_LEDGE_FALL  = 3,
    RAST_GOAT_PROBE_ENTER_LEAP_RISE   = 4
} RastanGoatGroundProbeResult;

enum
{
    RAST_GOAT_CONSTRUCTOR_ADDR = 0xF165,
    RAST_GOAT_DISPATCH_ADDR    = 0xF19D,
    RAST_GOAT_TABLE_ADDR       = 0xF1A5,
    RAST_GOAT_GROUND_ADDR      = 0xF1BB,
    RAST_GOAT_WORK_F637_ADDR   = 0xF637,
    RAST_GOAT_COMBAT_ADDR      = 0xF42D,
    RAST_GOAT_ATTACK_RECTS_ADDR = 0xF533,
    RAST_GOAT_ATTACK_SHAPES_ADDR = 0xF623,
    RAST_GOAT_BODY_HIT_ADDR    = 0xF66A,
    RAST_GOAT_NONLETHAL_HIT_ADDR = 0xF6EB,
    RAST_GROUND_PROBE_A2C9_ADDR = 0xA2C9,
    RAST_SKELETON_CONSTRUCTOR_ADDR = 0xF6F9,
    RAST_SKELETON_TABLE_ADDR = 0xF739,
    RAST_SKELETON_SINK_ADDR = 0xF9DB,
    RAST_SKELETON_SINK_TABLE_ADDR = 0xF9FC,
    RAST_SKELETON_ACTION2_TABLE_ADDR = 0xFACE,
    RAST_SKELETON_SINK_SELECT_ADDR = 0xFD1E
};

RastanDcbIndex Rastan_GoatConstruct(
    int16_t spawnX,
    int16_t incomingY,
    int16_t playerX);

uint16_t Rastan_GoatHandlerAddress(uint16_t action1);

RastanGoatWorkF637 Rastan_GoatBuildWorkF637(
    const RastanDcbView *goat);

/* Pure field/state part of $F1BB after resident helper $A2C9 returns. */
void Rastan_GoatApplyGroundProbe(
    RastanDcbView *goat,
    RastanGoatGroundProbeResult result,
    uint16_t probeY);

/* Pure field/motion parts of resident Action1 handlers. */
void Rastan_GoatAdvanceLeapRise(RastanDcbView *goat);
void Rastan_GoatAdvanceLeapFall(RastanDcbView *goat);
void Rastan_GoatAdvanceLedgeFallStart(RastanDcbView *goat);
void Rastan_GoatApplyLedgeGroundProbe(
    RastanDcbView *goat,
    bool groundCarrySet,
    int16_t rawDp0E);
void Rastan_GoatAdvanceStepUp(RastanDcbView *goat);
void Rastan_GoatAdvanceStepSettle(RastanDcbView *goat);

/* Pure controller/collision parts of $F42D..$F6D8. */
bool Rastan_GoatTryBeginAttack(
    RastanDcbView *goat, int16_t playerX, int16_t playerY);
bool Rastan_GoatFinishAttackIfComplete(RastanDcbView *goat);
uint16_t Rastan_GoatAdvanceAttackFrame(RastanDcbView *goat);
const RastanGoatRawAttackRecord *Rastan_GoatAttackRecord(
    const RastanDcbView *goat);
RastanGoatHitOutcome Rastan_GoatApplyAcceptedDamage(
    RastanDcbView *goat, uint16_t collisionReturn);
RastanGoatHitOutcome Rastan_GoatClassifyBodyHit(
    RastanDcbView *goat, int16_t playerX, int16_t playerY,
    uint16_t collisionReturn);

/* Skeleton/Spartoy $62 implementation conversion. */
RastanDcbIndex Rastan_SkeletonConstruct(
    int16_t spawnX, int16_t incomingY, int16_t playerX);
uint16_t Rastan_SkeletonHandlerAddress(uint16_t action1);
uint16_t Rastan_SkeletonAction2HandlerAddress(uint16_t action2);
void Rastan_SkeletonFacePlayer(RastanDcbView *skel, int16_t playerX);
void Rastan_SkeletonEnterSink(RastanDcbView *skel, uint16_t rngWord);
RastanSkeletonSinkUpdate Rastan_SkeletonAdvanceSink(
    RastanDcbView *skel);

#endif
