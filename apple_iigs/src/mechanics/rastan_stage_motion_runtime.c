/*
 CeimGS - Stage motion runtime

 Native stage mechanism movement and state transitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_stage_motion_runtime.h"

static const RastanShapeId kMuddyWaterShapes[7] = {
    0x0E00, 0x0E00, 0x0E01, 0x0E01, 0x0E02, 0x0E02, 0x0E03
};

uint16_t Rastan_MuddyWaterSeed(uint16_t rngWord)
{
    return rngWord & 0x0006u;
}

RastanShapeId Rastan_MuddyWaterAdvance(RastanDcbView *water)
{
    uint16_t oldStep = water->step1;
    uint16_t tableIndex = oldStep >> 1;

    /*
     * $7198/$719B increment memory twice, but $719E compares the accumulator
     * value loaded before those INCs.  Therefore old STEP1==12 draws slot 6
     * and resets stored STEP1 to zero in the same update.
     */
    water->step1 = (uint16_t)(oldStep + 2u);
    if (oldStep == 12u)
        water->step1 = 0;

    if (tableIndex > 6u)
        tableIndex = 6u; /* invalid external state guard, not shipping semantics */

    return kMuddyWaterShapes[tableIndex];
}

bool Rastan_StageMotionSpeedCandidate(uint16_t rngWord, uint16_t *speedOut)
{
    uint16_t speed = rngWord & 0x01FFu;
    if (speed < 0x0080u)
        return false;

    if (speedOut != 0)
        *speedOut = speed;
    return true;
}

static void init_motion_fields(
    RastanDcbView *v, uint16_t acceptedSpeed,
    uint16_t phaseWord, RastanShapeId shape)
{
    uint16_t pause = (uint16_t)((phaseWord & 0x001Fu) + 1u);

    v->xtra3 = pause;
    v->step2 = pause;
    v->step1 = phaseWord & 0x0FFFu;
    v->xtra1 = acceptedSpeed;
    v->xtra2 = shape;
    v->timer = 0x7FFFu;
}

RastanDcbIndex Rastan_FloatingRockConstruct(
    int16_t x, int16_t y, uint16_t acceptedSpeed,
    uint16_t phaseWord, RastanShapeId shape)
{
    RastanDcbIndex dcb = Rastan_DcbAlloc(RAST_FLOATING_ROCK_TYPE, x, y);
    RastanDcbView v = Rastan_DcbRead(dcb);

    /* $5E5A..$5E80. */
    v.shapeSet = 2u;
    init_motion_fields(&v, acceptedSpeed, phaseWord, shape);

    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

RastanDcbIndex Rastan_OscillatingBoulderConstruct(
    int16_t x, int16_t y, uint16_t acceptedSpeed,
    uint16_t phaseWord, RastanShapeId shape)
{
    RastanDcbIndex dcb = Rastan_DcbAlloc(RAST_OSCILLATING_BOULDER_TYPE, x, y);
    RastanDcbView v = Rastan_DcbRead(dcb);

    /* $5EC4..$5EEA.  Shipping shape set is explicitly 3, not 2. */
    v.shapeSet = 3u;
    init_motion_fields(&v, acceptedSpeed, phaseWord, shape);

    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

static void advance_pause(RastanDcbView *rock)
{
    rock->step2 = (uint16_t)(rock->step2 - 1u);
    if (rock->step2 == 0u)
        rock->action1 = (uint16_t)(rock->action1 + 2u);
}

static void advance_outward(RastanDcbView *rock, uint16_t limit)
{
    uint16_t next = (uint16_t)(rock->step1 + rock->xtra1);

    if (next >= limit)
    {
        rock->action1 = RAST_STAGE_MOTION_PAUSE_OUTER;
        rock->step2 = rock->xtra3;
    }

    rock->step1 = next;
}

static void advance_inward_floating(RastanDcbView *rock)
{
    uint16_t old = rock->step1;

    /*
     * $7218..$722D: on unsigned borrow the controller changes to the inner
     * pause state and reloads STEP2, then stores the OLD STEP1 rather than
     * clamping it to zero.
     */
    if (old < rock->xtra1)
    {
        rock->action1 = RAST_STAGE_MOTION_PAUSE_INNER;
        rock->step2 = rock->xtra3;
        rock->step1 = old;
    }
    else
    {
        rock->step1 = (uint16_t)(old - rock->xtra1);
    }
}

static void advance_inward_boulder(RastanDcbView *rock)
{
    if (rock->step1 < rock->xtra1)
    {
        rock->action1 = RAST_STAGE_MOTION_PAUSE_INNER;
        rock->step2 = rock->xtra3;
        rock->step1 = 0;
    }
    else
    {
        rock->step1 = (uint16_t)(rock->step1 - rock->xtra1);
    }
}

static RastanStageMotionPose make_floating_pose(
    const RastanDcbView *rock)
{
    RastanStageMotionPose pose;
    uint16_t displacement = (rock->step1 >> 8) & 0x00FFu;

    /* $71C8/$71D0: type $44 adds the captured displacement to POSX. */
    pose.displacementPixels = displacement;
    pose.x = (int16_t)(rock->x + (int16_t)displacement);
    pose.y = rock->y;
    pose.shape = rock->xtra2;
    pose.secondaryHitboxPointer = RAST_DISABLED_SECONDARY_HITBOX;

    /* $7258 reaches $3FC1 even when the captured displacement is zero. */
    pose.collisionActive = true;
    return pose;
}

static RastanStageMotionPose make_boulder_pose(
    const RastanDcbView *rock)
{
    RastanStageMotionPose pose;
    uint16_t displacement = (rock->step1 >> 8) & 0x00FFu;

    /*
     * $72A8..$72C1: type $46 stores POSY, then subtracts the captured
     * displacement from POSY.  X remains the authored POSX.
     */
    pose.displacementPixels = displacement;
    pose.x = rock->x;
    pose.y = (int16_t)(rock->y - (int16_t)displacement);
    pose.shape = rock->xtra2;
    pose.secondaryHitboxPointer = RAST_DISABLED_SECONDARY_HITBOX;

    /* $731A: zero displacement skips the moving-solid collision/support path. */
    pose.collisionActive = displacement != 0u;
    return pose;
}

RastanStageMotionPose Rastan_FloatingRockAdvance(RastanDcbView *rock)
{
    RastanStageMotionPose pose;

    /*
     * $71C8 captures the visible displacement BEFORE the state update, and
     * drawing/collision later in the same handler uses that captured value.
     */
    pose = make_floating_pose(rock);

    switch (rock->action1)
    {
    case RAST_STAGE_MOTION_PAUSE_INNER:
    case RAST_STAGE_MOTION_PAUSE_OUTER:
        advance_pause(rock);
        break;

    case RAST_STAGE_MOTION_OUTWARD:
        advance_outward(rock, RAST_FLOATING_ROCK_LIMIT);
        break;

    case RAST_STAGE_MOTION_INWARD:
        advance_inward_floating(rock);
        break;

    default:
        break;
    }

    return pose;
}

RastanStageMotionPose Rastan_OscillatingBoulderAdvance(RastanDcbView *rock)
{
    RastanStageMotionPose pose;

    /*
     * $72A8 captures STEP1 high byte first.  The displaced solid is rendered
     * at baseY-displacement; X remains fixed. Zero displacement skips the
     * collision/support path.
     */
    pose = make_boulder_pose(rock);

    switch (rock->action1)
    {
    case RAST_STAGE_MOTION_PAUSE_INNER:
    case RAST_STAGE_MOTION_PAUSE_OUTER:
        advance_pause(rock);
        break;

    case RAST_STAGE_MOTION_OUTWARD:
        advance_outward(rock, RAST_BOULDER_LIMIT);
        break;

    case RAST_STAGE_MOTION_INWARD:
        advance_inward_boulder(rock);
        break;

    default:
        break;
    }

    return pose;
}
