/*
 CeimGS - Climbing warrior movement interface

 Types and declarations for climbing warrior movement.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBB_MOVEMENT_RUNTIME_H
#define RASTAN_DCBB_MOVEMENT_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_dcbb_melee_climber.h"

typedef enum RastanDcbbGroundProbeResult
{
    /* Exact return-value mapping at caller $F0C3 after helper $FA63. */
    RAST_DCBB_PROBE_REVERSE_DIRECTION = 0,
    RAST_DCBB_PROBE_ADVANCE_X         = 1,
    RAST_DCBB_PROBE_ENTER_STEP_UP     = 2,
    RAST_DCBB_PROBE_ENTER_LEDGE_FALL  = 3,
    RAST_DCBB_PROBE_ENTER_LEAP_RISE   = 4,
    RAST_DCBB_PROBE_ENTER_ROPE_ATTACH = 5
} RastanDcbbGroundProbeResult;

typedef enum RastanDcbbRopeContinuity
{
    /* Proven caller-visible outcomes of helper $F4CD. */
    RAST_DCBB_ROPE_CONTINUE = 0,
    RAST_DCBB_ROPE_REVERSE_CLIMB,
    RAST_DCBB_ROPE_DETACH_LEFT,
    RAST_DCBB_ROPE_DETACH_RIGHT
} RastanDcbbRopeContinuity;

typedef enum RastanDcbbAttachUpdate
{
    RAST_DCBB_ATTACH_SEARCHING = 0,
    RAST_DCBB_ATTACH_CAPTURED_ROPE,
    RAST_DCBB_ATTACH_FELL_AWAY
} RastanDcbbAttachUpdate;

enum
{
    RAST_DCBB_CONSTRUCTOR_ADDR = 0xF05B,
    RAST_DCBB_ACTION1_TABLE_ADDR = 0xF0A5,
    RAST_DCBB_GROUND_ADDR = 0xF0C3,
    RAST_DCBB_LEAP_RISE_ADDR = 0xF180,
    RAST_DCBB_LEAP_FALL_ADDR = 0xF1F7,
    RAST_DCBB_LEDGE_START_ADDR = 0xF260,
    RAST_DCBB_LEDGE_FALL_ADDR = 0xF2C2,
    RAST_DCBB_STEP_UP_ADDR = 0xF31A,
    RAST_DCBB_STEP_SETTLE_ADDR = 0xF37D,
    RAST_DCBB_ROPE_ATTACH_ADDR = 0xF3D3,
    RAST_DCBB_ROPE_CAPTURE_ADDR = 0xF44F,
    RAST_DCBB_ROPE_UP_ADDR = 0xF474,
    RAST_DCBB_ROPE_CONTINUITY_ADDR = 0xF4CD,
    RAST_DCBB_ROPE_DOWN_ADDR = 0xF563,
    RAST_DCBB_GROUND_HELPER_ADDR = 0xFA63,
    RAST_DCBB_ROPE_SAMPLE_ADDR = 0xFC59
};

RastanDcbIndex Rastan_DcbbConstruct(
    int16_t spawnX,
    int16_t incomingY,
    int16_t playerX,
    uint16_t xtra2);

uint16_t Rastan_DcbbAction1HandlerAddress(uint16_t action1);

void Rastan_DcbbApplyGroundProbe(
    RastanDcbView *fighter,
    RastanDcbbGroundProbeResult result,
    uint16_t probeY);

void Rastan_DcbbAdvanceLeapRise(RastanDcbView *fighter);
void Rastan_DcbbAdvanceLeapFall(RastanDcbView *fighter);
void Rastan_DcbbAdvanceLedgeFallStart(RastanDcbView *fighter);

void Rastan_DcbbApplyLedgeGroundProbe(
    RastanDcbView *fighter,
    bool groundCarrySet,
    int16_t rawDp0E);

void Rastan_DcbbAdvanceStepUp(RastanDcbView *fighter);
void Rastan_DcbbAdvanceStepSettle(RastanDcbView *fighter);

/*
 * $F44F capture path. `ropePresent` is the nonzero/zero result of $FC59.
 * If captured, the fighter snaps to the 16-unit rope-cell center.
 */
bool Rastan_DcbbTryCaptureRopeDown(
    RastanDcbView *fighter,
    bool ropePresent);

bool Rastan_DcbbTryCaptureRope(
    RastanDcbView *fighter,
    bool ropePresent);

/*
 * Pure state portion of $F3D3 when $F44F did not capture a rope.
 * `verticalProbeDelta` is the value returned by resident $37B1 for the
 * current six-step search probe.
 */
RastanDcbbAttachUpdate Rastan_DcbbAdvanceRopeAttachSearch(
    RastanDcbView *fighter,
    int16_t verticalProbeDelta);

uint16_t Rastan_DcbbRopeAttachProbeValue(const RastanDcbView *fighter);

void Rastan_DcbbApplyRopeUpContinuity(
    RastanDcbView *fighter,
    RastanDcbbRopeContinuity result);

void Rastan_DcbbApplyRopeDownContinuity(
    RastanDcbView *fighter,
    RastanDcbbRopeContinuity result);

uint16_t Rastan_DcbbAdvanceRopeUpFrame(RastanDcbView *fighter);
uint16_t Rastan_DcbbAdvanceRopeDownFrame(RastanDcbView *fighter);

#endif
