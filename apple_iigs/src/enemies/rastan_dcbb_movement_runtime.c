/*
 CeimGS - Climbing warrior movement

 Native movement, climbing and action transitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbb_movement_runtime.h"

static const uint16_t kAction1Handlers[12] = {
    0xF0BD, 0xF0C3, 0xF180, 0xF1F7,
    0xF260, 0xF2C2, 0xF31A, 0xF37D,
    0xF0BD, 0xF3D3, 0xF474, 0xF563
};

static const int16_t kLeapRiseY[4] = { -4, -3, -2, -1 };
static const int16_t kLeapFallY[4] = {  1,  2,  3,  4 };
static const int16_t kStepUpY[5]   = { -6, -6, -6, -6, -8 };
static const int16_t kSettleY[4]   = { -4, -2, -1, -1 };

/* $F443: A values supplied successively to resident $37B1 in Action1 $12. */
static const int16_t kRopeAttachProbe[6] = { -11, -9, -7, -5, -3, -1 };

static const uint16_t kRopeUpShapes[7] = {
    0x0715, 0x0715, 0x0716, 0x0716, 0x0717, 0x0717, 0x0718
};

static const uint16_t kRopeDownShapes[7] = {
    0x0718, 0x0718, 0x0717, 0x0717, 0x0716, 0x0716, 0x0715
};

static void sync_face_from_vx(RastanDcbView *fighter)
{
    fighter->face = ((int16_t)fighter->xtra1 < 0) ? 0x0000u : 0x8000u;
}

RastanDcbIndex Rastan_DcbbConstruct(
    int16_t spawnX,
    int16_t incomingY,
    int16_t playerX,
    uint16_t xtra2)
{
    /* $F05B: TYA / SEC / SBC #$0019 before allocator $3807. */
    const int16_t spawnY = (int16_t)(incomingY - 25);
    RastanDcbIndex dcb = Rastan_DcbAlloc(
        RAST_DCBB_MELEE_CLIMBER_TYPE, spawnX, spawnY);
    RastanDcbView v = Rastan_DcbRead(dcb);

    v.shapeSet = 2;
    v.life = RAST_DCBB_MELEE_CLIMBER_LIFE;
    v.timer = 0;
    v.xtra2 = xtra2;
    v.xtra3 = 0;
    v.action1 = RAST_DCBB_FIGHTER_GROUND_MOVE;

    if ((uint16_t)playerX >= (uint16_t)v.x)
    {
        v.xtra1 = 0x0002u;
        v.face = 0x8000u;
    }
    else
    {
        v.xtra1 = 0xFFFEu;
        v.face = 0x0000u;
    }

    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

uint16_t Rastan_DcbbAction1HandlerAddress(uint16_t action1)
{
    if ((action1 & 1u) != 0u || action1 > RAST_DCBB_FIGHTER_ROPE_CLIMB_DOWN)
        return 0;
    return kAction1Handlers[action1 >> 1];
}

void Rastan_DcbbApplyGroundProbe(
    RastanDcbView *fighter,
    RastanDcbbGroundProbeResult result,
    uint16_t probeY)
{
    switch (result)
    {
    case RAST_DCBB_PROBE_REVERSE_DIRECTION:
        fighter->xtra1 = (uint16_t)(-(int16_t)fighter->xtra1);
        sync_face_from_vx(fighter);
        break;

    case RAST_DCBB_PROBE_ADVANCE_X:
        fighter->x = (int16_t)(fighter->x + (int16_t)fighter->xtra1);
        break;

    case RAST_DCBB_PROBE_ENTER_STEP_UP:
        fighter->action1 = RAST_DCBB_FIGHTER_STEP_UP;
        fighter->step1 = 0;
        fighter->step2 = probeY;
        break;

    case RAST_DCBB_PROBE_ENTER_LEDGE_FALL:
        fighter->action1 = RAST_DCBB_FIGHTER_LEDGE_FALL_START;
        fighter->step1 = 0;
        break;

    case RAST_DCBB_PROBE_ENTER_LEAP_RISE:
        fighter->action1 = RAST_DCBB_FIGHTER_LEAP_RISE;
        fighter->step1 = 0;
        break;

    case RAST_DCBB_PROBE_ENTER_ROPE_ATTACH:
        fighter->action1 = RAST_DCBB_FIGHTER_ROPE_ATTACH;
        fighter->step1 = 0;
        /*
         * Shipping $F137 also writes FACE from the sign of XTRA1 before
         * tail-jumping into the rope transition.
         */
        sync_face_from_vx(fighter);
        break;
    }
}

void Rastan_DcbbAdvanceLeapRise(RastanDcbView *fighter)
{
    uint16_t i = fighter->step1;

    if (i >= 4u)
    {
        fighter->action1 = RAST_DCBB_FIGHTER_LEAP_FALL;
        fighter->step1 = 0;
        return;
    }

    fighter->step1 = (uint16_t)(i + 1u);
    fighter->y = (int16_t)(fighter->y + kLeapRiseY[i]);
    fighter->x = (int16_t)(fighter->x + 2 * (int16_t)fighter->xtra1);
    sync_face_from_vx(fighter);
}

void Rastan_DcbbAdvanceLeapFall(RastanDcbView *fighter)
{
    uint16_t i = fighter->step1;

    if (i >= 4u)
    {
        fighter->action1 = RAST_DCBB_FIGHTER_GROUND_MOVE;
        fighter->step1 = 0;
        return;
    }

    fighter->step1 = (uint16_t)(i + 1u);
    fighter->y = (int16_t)(fighter->y + kLeapFallY[i]);
    fighter->x = (int16_t)(fighter->x + 2 * (int16_t)fighter->xtra1);
}

void Rastan_DcbbAdvanceLedgeFallStart(RastanDcbView *fighter)
{
    uint16_t i = fighter->step1;

    if (i >= 4u)
    {
        fighter->action1 = RAST_DCBB_FIGHTER_LEDGE_FALL;
        fighter->step1 = 0;
        return;
    }

    fighter->step1 = (uint16_t)(i + 1u);
    fighter->y = (int16_t)(fighter->y + kLeapFallY[i]);
    fighter->x = (int16_t)(fighter->x + (int16_t)fighter->xtra1);
}

void Rastan_DcbbApplyLedgeGroundProbe(
    RastanDcbView *fighter,
    bool groundCarrySet,
    int16_t rawDp0E)
{
    if (groundCarrySet)
    {
        fighter->action1 = RAST_DCBB_FIGHTER_GROUND_MOVE;
        fighter->step1 = 0;
        /*
         * $F2D4..$F2E8:
         * ((POSY + DP:$0E + 4) & $FFE0) - $0019.
         */
        fighter->y = (int16_t)(
            (((uint16_t)(fighter->y + rawDp0E + 4)) & 0xFFE0u) - 26);
    }
    else
    {
        fighter->y = (int16_t)(fighter->y + 6);
    }
}

void Rastan_DcbbAdvanceStepUp(RastanDcbView *fighter)
{
    uint16_t i = fighter->step1;
    fighter->step1 = (uint16_t)(i + 1u);

    if (i >= 4u)
    {
        fighter->step1 = 0;
        fighter->step2 = (uint16_t)(fighter->step2 - 1u);
        if (fighter->step2 == 0u)
        {
            fighter->action1 = RAST_DCBB_FIGHTER_STEP_SETTLE;
            return;
        }
        i = 4u;
    }

    fighter->y = (int16_t)(fighter->y + kStepUpY[i]);
    sync_face_from_vx(fighter);
}

void Rastan_DcbbAdvanceStepSettle(RastanDcbView *fighter)
{
    uint16_t i = fighter->step1;
    fighter->step1 = (uint16_t)(i + 1u);

    if (i >= 4u)
    {
        fighter->action1 = RAST_DCBB_FIGHTER_GROUND_MOVE;
        fighter->step1 = 0;
        return;
    }

    fighter->x = (int16_t)(fighter->x + (int16_t)fighter->xtra1);
    fighter->y = (int16_t)(fighter->y + kSettleY[i]);
}

bool Rastan_DcbbTryCaptureRopeDown(
    RastanDcbView *fighter,
    bool ropePresent)
{
    /*
     * Ground/leap helper `$F53E`. On nonzero `$FC59`, it discards the caller
     * return and tail-enters `$F563`.
     */
    if (!ropePresent)
        return false;

    fighter->action1 = RAST_DCBB_FIGHTER_ROPE_CLIMB_DOWN;
    fighter->action2 = 0;
    fighter->step1 = 0;
    fighter->x = (int16_t)(((uint16_t)fighter->x & 0xFFF0u) | 0x0008u);
    return true;
}

bool Rastan_DcbbTryCaptureRope(
    RastanDcbView *fighter,
    bool ropePresent)
{
    /*
     * $F44F:
     * zero from $FC59 -> RTS to the attach/search state;
     * nonzero -> discard caller return, switch to $14 and tail-enter $F474.
     */
    if (!ropePresent)
        return false;

    fighter->action1 = RAST_DCBB_FIGHTER_ROPE_CLIMB_UP;
    fighter->action2 = 0;
    fighter->step1 = 0;
    fighter->x = (int16_t)(((uint16_t)fighter->x & 0xFFF0u) | 0x0008u);
    return true;
}

uint16_t Rastan_DcbbRopeAttachProbeValue(const RastanDcbView *fighter)
{
    if (fighter->step1 >= 6u)
        return 0;
    return (uint16_t)kRopeAttachProbe[fighter->step1];
}

RastanDcbbAttachUpdate Rastan_DcbbAdvanceRopeAttachSearch(
    RastanDcbView *fighter,
    int16_t verticalProbeDelta)
{
    uint16_t i = fighter->step1;

    /*
     * `$F3D3` calls $F44F before this point. If no rope was captured, it
     * performs at most six search/probe updates. STEP1 reaching 6 changes
     * Action1 to $08 (ledge-fall start).
     */
    if (i >= 6u)
    {
        fighter->action1 = RAST_DCBB_FIGHTER_LEDGE_FALL_START;
        fighter->step1 = 0;
        return RAST_DCBB_ATTACH_FELL_AWAY;
    }

    fighter->step1 = (uint16_t)(i + 1u);
    fighter->y = (int16_t)(fighter->y + verticalProbeDelta);
    sync_face_from_vx(fighter);
    return RAST_DCBB_ATTACH_SEARCHING;
}

static void detach_from_rope(RastanDcbView *fighter, int16_t vx)
{
    fighter->xtra1 = (uint16_t)vx;
    fighter->face = (vx < 0) ? 0x0000u : 0x8000u;
    fighter->action1 = RAST_DCBB_FIGHTER_LEDGE_FALL_START;
    fighter->step1 = 0;
}

void Rastan_DcbbApplyRopeUpContinuity(
    RastanDcbView *fighter,
    RastanDcbbRopeContinuity result)
{
    switch (result)
    {
    case RAST_DCBB_ROPE_CONTINUE:
        break;
    case RAST_DCBB_ROPE_REVERSE_CLIMB:
        fighter->action1 = RAST_DCBB_FIGHTER_ROPE_CLIMB_DOWN;
        fighter->step1 = 0;
        break;
    case RAST_DCBB_ROPE_DETACH_LEFT:
        detach_from_rope(fighter, -2);
        break;
    case RAST_DCBB_ROPE_DETACH_RIGHT:
        detach_from_rope(fighter, +2);
        break;
    }
}

void Rastan_DcbbApplyRopeDownContinuity(
    RastanDcbView *fighter,
    RastanDcbbRopeContinuity result)
{
    switch (result)
    {
    case RAST_DCBB_ROPE_CONTINUE:
        break;
    case RAST_DCBB_ROPE_REVERSE_CLIMB:
        fighter->action1 = RAST_DCBB_FIGHTER_ROPE_CLIMB_UP;
        fighter->step1 = 0;
        break;
    case RAST_DCBB_ROPE_DETACH_LEFT:
        detach_from_rope(fighter, -2);
        break;
    case RAST_DCBB_ROPE_DETACH_RIGHT:
        detach_from_rope(fighter, +2);
        break;
    }
}

uint16_t Rastan_DcbbAdvanceRopeUpFrame(RastanDcbView *fighter)
{
    uint16_t i = fighter->step1;

    fighter->y = (int16_t)(fighter->y - 2);
    fighter->step1 = (uint16_t)(i + 1u);
    if (fighter->step1 >= 7u)
        fighter->step1 = 0;

    return kRopeUpShapes[i % 7u];
}

uint16_t Rastan_DcbbAdvanceRopeDownFrame(RastanDcbView *fighter)
{
    uint16_t i = fighter->step1;

    fighter->y = (int16_t)(fighter->y + 2);
    fighter->step1 = (uint16_t)(i + 1u);
    if (fighter->step1 >= 7u)
        fighter->step1 = 0;

    return kRopeDownShapes[i % 7u];
}
