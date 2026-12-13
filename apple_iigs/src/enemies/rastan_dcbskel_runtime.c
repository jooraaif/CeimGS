/*
 CeimGS - Goat Man and Skeleton runtime

 Native movement, attack and resident object state updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbskel_runtime.h"
#include "rastan_resident_range.h"
#include "rastan_dcbskel_enemies.h"

static const uint16_t kGoatHandlers[8] = {
    0xF1B5, 0xF1BB, 0xF255, 0xF2B1,
    0xF2FF, 0xF34C, 0xF392, 0xF3E6
};


static const uint16_t kSkeletonHandlers[10] = {
    0xF74D, 0xF753, 0xF7EE, 0xF850, 0xF8A4,
    0xF8F7, 0xF940, 0xF994, 0xF74D, 0xF9DB
};

static const uint16_t kSkeletonAction2Handlers[4] = {
    0xFC66, 0xFB2B, 0xFAD6, 0xFBC2
};

static const int16_t kLeapRiseY[4] = { -4, -3, -2, -1 };
static const int16_t kLeapFallY[4] = {  1,  2,  3,  4 };
static const int16_t kStepUpY[5]   = { -6, -6, -6, -6, -8 };
static const int16_t kSettleY[4]   = { -4, -2, -1, -1 };

static const uint16_t kGoatAttackShapes[10] = {
    0x0F02, 0x0F03, 0x0F03, 0x0F03, 0x0F01,
    0x0F01, 0x0F03, 0x0F03, 0x0F03, 0x0F02
};

/* $F533..$F622: 10 left-facing + 10 right-facing raw six-word records. */
static const RastanGoatRawAttackRecord kGoatAttackRecords[2][10] = {
    {
        {{ -3, -2,  -6, -3,  -3,  -4 }},
        {{-20,  0, -10, -7, -15, -10 }},
        {{-20,  0, -10, -7, -15, -10 }},
        {{-20,  0, -10, -7, -15, -10 }},
        {{ -3, -2,  -6, -3,  -3,  -4 }},
        {{ -3, -2,  -6, -3,  -3,  -4 }},
        {{-20,  0, -10, -7, -15, -10 }},
        {{-20,  0, -10, -7, -15, -10 }},
        {{-20,  0, -10, -7, -15, -10 }},
        {{ -3, -2,  -6, -3,  -3,  -4 }}
    },
    {
        {{ 2,  3,  -6, -3,  3,  -4 }},
        {{ 0, 20, -10, -7, 15, -10 }},
        {{ 0, 20, -10, -7, 15, -10 }},
        {{ 0, 20, -10, -7, 15, -10 }},
        {{ 2,  3,  -6, -3,  3,  -4 }},
        {{ 2,  3,  -6, -3,  3,  -4 }},
        {{ 0, 20, -10, -7, 15, -10 }},
        {{ 0, 20, -10, -7, 15, -10 }},
        {{ 0, 20, -10, -7, 15, -10 }},
        {{ 2,  3,  -6, -3,  3,  -4 }}
    }
};

static void goat_sync_face_from_vx(RastanDcbView *goat)
{
    goat->face = ((int16_t)goat->xtra1 < 0) ? 0x0000u : 0x8000u;
}

RastanDcbIndex Rastan_GoatConstruct(
    int16_t spawnX,
    int16_t incomingY,
    int16_t playerX)
{
    const int16_t spawnY = (int16_t)(incomingY - 28);
    RastanDcbIndex dcb = Rastan_DcbAlloc(
        RAST_DCBSKEL_GOAT_MAN_TYPE, spawnX, spawnY);
    RastanDcbView v = Rastan_DcbRead(dcb);

    v.shapeSet = 2;
    v.life = RAST_DCBSKEL_GOAT_MAN_LIFE;
    v.action1 = RAST_GOAT_GROUND_MOVE;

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

uint16_t Rastan_GoatHandlerAddress(uint16_t action1)
{
    if ((action1 & 1u) != 0u || action1 > RAST_GOAT_STEP_SETTLE)
        return 0;
    return kGoatHandlers[action1 >> 1];
}

RastanGoatWorkF637 Rastan_GoatBuildWorkF637(
    const RastanDcbView *goat)
{
    RastanGoatWorkF637 w;
    const int16_t vx = (int16_t)goat->xtra1;

    w.anchorX = (int16_t)(goat->x + ((vx < 0) ? -8 : 8));
    w.anchorY = goat->y;
    w.face = goat->face;
    w.raw50 = -15;
    w.raw52 = 28;
    w.raw54 = -2;
    w.raw56 = 3;
    return w;
}

void Rastan_GoatApplyGroundProbe(
    RastanDcbView *goat,
    RastanGoatGroundProbeResult result,
    uint16_t probeY)
{
    switch (result)
    {
    case RAST_GOAT_PROBE_REVERSE_DIRECTION:
        goat->xtra1 = (uint16_t)(-(int16_t)goat->xtra1);
        goat_sync_face_from_vx(goat);
        break;

    case RAST_GOAT_PROBE_ADVANCE_X:
        goat->x = (int16_t)(goat->x + (int16_t)goat->xtra1);
        break;

    case RAST_GOAT_PROBE_ENTER_STEP_UP:
        goat->action1 = RAST_GOAT_STEP_UP;
        goat->step1 = 0;
        goat->step2 = probeY;
        break;

    case RAST_GOAT_PROBE_ENTER_LEDGE_FALL:
        goat->action1 = RAST_GOAT_LEDGE_FALL_START;
        goat->step1 = 0;
        break;

    case RAST_GOAT_PROBE_ENTER_LEAP_RISE:
        goat->action1 = RAST_GOAT_LEAP_RISE;
        goat->step1 = 0;
        break;
    }
}

void Rastan_GoatAdvanceLeapRise(RastanDcbView *goat)
{
    uint16_t i = goat->step1;
    if (i >= 4u)
    {
        goat->action1 = RAST_GOAT_LEAP_FALL;
        goat->step1 = 0;
        return;
    }

    goat->step1 = (uint16_t)(i + 1u);
    goat->y = (int16_t)(goat->y + kLeapRiseY[i]);
    goat->x = (int16_t)(goat->x + 2 * (int16_t)goat->xtra1);
    goat_sync_face_from_vx(goat);
}

void Rastan_GoatAdvanceLeapFall(RastanDcbView *goat)
{
    uint16_t i = goat->step1;
    if (i >= 4u)
    {
        goat->action1 = RAST_GOAT_GROUND_MOVE;
        goat->step1 = 0;
        return;
    }

    goat->step1 = (uint16_t)(i + 1u);
    goat->y = (int16_t)(goat->y + kLeapFallY[i]);
    goat->x = (int16_t)(goat->x + 2 * (int16_t)goat->xtra1);
}

void Rastan_GoatAdvanceLedgeFallStart(RastanDcbView *goat)
{
    uint16_t i = goat->step1;
    if (i >= 4u)
    {
        goat->action1 = RAST_GOAT_LEDGE_FALL;
        goat->step1 = 0;
        return;
    }

    goat->step1 = (uint16_t)(i + 1u);
    goat->y = (int16_t)(goat->y + kLeapFallY[i]);
    goat->x = (int16_t)(goat->x + (int16_t)goat->xtra1);
}

void Rastan_GoatApplyLedgeGroundProbe(
    RastanDcbView *goat,
    bool groundCarrySet,
    int16_t rawDp0E)
{
    if (groundCarrySet)
    {
        goat->action1 = RAST_GOAT_GROUND_MOVE;
        goat->step1 = 0;
        goat->y = (int16_t)((((uint16_t)(goat->y + rawDp0E + 4)) & 0xFFE0u) - 29);
    }
    else
    {
        goat->y = (int16_t)(goat->y + 6);
    }
}

void Rastan_GoatAdvanceStepUp(RastanDcbView *goat)
{
    uint16_t i = goat->step1;
    goat->step1 = (uint16_t)(i + 1u);

    if (i >= 4u)
    {
        goat->step1 = 0;
        goat->step2 = (uint16_t)(goat->step2 - 1u);
        if (goat->step2 == 0u)
        {
            goat->action1 = RAST_GOAT_STEP_SETTLE;
            return;
        }
        i = 4u;
    }

    goat->y = (int16_t)(goat->y + kStepUpY[i]);
    goat_sync_face_from_vx(goat);
}

void Rastan_GoatAdvanceStepSettle(RastanDcbView *goat)
{
    uint16_t i = goat->step1;
    goat->step1 = (uint16_t)(i + 1u);

    if (i >= 4u)
    {
        goat->action1 = RAST_GOAT_GROUND_MOVE;
        goat->step1 = 0;
        return;
    }

    goat->x = (int16_t)(goat->x + (int16_t)goat->xtra1);
    goat->y = (int16_t)(goat->y + kSettleY[i]);
}


bool Rastan_GoatTryBeginAttack(
    RastanDcbView *goat, int16_t playerX, int16_t playerY)
{
    /* $F4CE: strict |dx|<20 and |dy|<50. */
    if (Rastan_ModularAttackDistance(playerX, goat->x) >= 20u ||
        Rastan_ModularAttackDistance(playerY, goat->y) >= 50u)
        return false;

    goat->action2 = (uint16_t)(goat->action2 + 1u); /* shipping INC */
    goat->step2 = 0;
    goat->action1 = RAST_GOAT_COMBAT_DRAW;
    return true;
}

bool Rastan_GoatFinishAttackIfComplete(RastanDcbView *goat)
{
    /* $F43B: completion is tested before processing frame STEP2==10. */
    if (goat->action2 == 0u || goat->step2 != 10u)
        return false;

    goat->step2 = 0;
    goat->action2 = 0;
    goat->action1 = RAST_GOAT_GROUND_MOVE;
    return true;
}

uint16_t Rastan_GoatAdvanceAttackFrame(RastanDcbView *goat)
{
    uint16_t i = goat->step2;
    if (i >= 10u)
        return 0;

    goat->step2 = (uint16_t)(i + 1u);
    return kGoatAttackShapes[i];
}

const RastanGoatRawAttackRecord *Rastan_GoatAttackRecord(
    const RastanDcbView *goat)
{
    uint16_t i = goat->step2;
    uint16_t facingRight = (goat->face & 0x8000u) ? 1u : 0u;
    if (i >= 10u)
        return 0;
    return &kGoatAttackRecords[facingRight][i];
}

RastanGoatHitOutcome Rastan_GoatApplyAcceptedDamage(
    RastanDcbView *goat, uint16_t collisionReturn)
{
    /* Both $F480 and $F6A3 keep only the low byte returned by $3FC1. */
    uint16_t damage = collisionReturn & 0x00FFu;
    if (damage == 0u)
        return RAST_GOAT_HIT_NONE;

    if (damage >= goat->life)
    {
        goat->life = (uint16_t)(goat->life - damage); /* preserve wrapped store */
        return RAST_GOAT_HIT_KILLED;
    }

    goat->life = (uint16_t)(goat->life - damage);
    return RAST_GOAT_HIT_SURVIVED;
}

RastanGoatHitOutcome Rastan_GoatClassifyBodyHit(
    RastanDcbView *goat, int16_t playerX, int16_t playerY,
    uint16_t collisionReturn)
{
    /* $F66A: collision is skipped and object cleanup is taken outside this box. */
    if (Rastan_UnsignedCoordinateDistance(playerX, goat->x) >= 0x0100u ||
        Rastan_UnsignedCoordinateDistance(playerY, goat->y) >= 0x0140u)
        return RAST_GOAT_HIT_OFFSCREEN_CLEANUP;

    return Rastan_GoatApplyAcceptedDamage(goat, collisionReturn);
}


RastanDcbIndex Rastan_SkeletonConstruct(
    int16_t spawnX, int16_t incomingY, int16_t playerX)
{
    /* $F6F9: TYA / SEC / SBC #$001A before allocator $3807. */
    const int16_t spawnY = (int16_t)(incomingY - 26);
    RastanDcbIndex dcb = Rastan_DcbAlloc(
        RAST_DCBSKEL_SKELETON_TYPE, spawnX, spawnY);
    RastanDcbView v = Rastan_DcbRead(dcb);

    v.shapeSet = 2;
    v.life = RAST_DCBSKEL_SKELETON_LIFE;
    v.action1 = RAST_SKEL_GROUND_MOVE;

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

uint16_t Rastan_SkeletonHandlerAddress(uint16_t action1)
{
    if ((action1 & 1u) != 0u || action1 > RAST_SKEL_GROUND_SINK)
        return 0;
    return kSkeletonHandlers[action1 >> 1];
}

uint16_t Rastan_SkeletonAction2HandlerAddress(uint16_t action2)
{
    if ((action2 & 1u) != 0u || action2 > RAST_SKEL_ATTACK_LOW)
        return 0;
    return kSkeletonAction2Handlers[action2 >> 1];
}

void Rastan_SkeletonFacePlayer(RastanDcbView *skel, int16_t playerX)
{
    /* $F9DB and constructor use the same facing/velocity convention. */
    if ((uint16_t)playerX >= (uint16_t)skel->x)
    {
        skel->xtra1 = 0x0002u;
        skel->face = 0x8000u;
    }
    else
    {
        skel->xtra1 = 0xFFFEu;
        skel->face = 0x0000u;
    }
}

void Rastan_SkeletonEnterSink(RastanDcbView *skel, uint16_t rngWord)
{
    /* $FD1E: (RNG & $001F) + 8, then exact state-field reset. */
    skel->xtra2 = (uint16_t)((rngWord & 0x001Fu) + 8u);
    skel->action1 = RAST_SKEL_GROUND_SINK;
    skel->step1 = 0;
    skel->action2 = 0;
    skel->step2 = 0;
}

RastanSkeletonSinkUpdate Rastan_SkeletonAdvanceSink(
    RastanDcbView *skel)
{
    /*
     * $F9FC table: Action2 0 -> $FA02, 2 -> $FA23, 4 -> $FA3A.
     * Each shipping phase renders via $FA5B BEFORE this state update.
     */
    switch (skel->action2)
    {
    case 0x0000u:
        skel->step2 = (uint16_t)(skel->step2 + 4u);
        if (skel->step2 >= 22u)
        {
            skel->step2 = 22u;
            skel->action2 = 0x0002u;
        }
        return RAST_SKEL_SINK_CONTINUE;

    case 0x0002u:
        skel->step1 = (uint16_t)(skel->step1 + 1u);
        if (skel->step1 >= skel->xtra2)
            skel->action2 = 0x0004u;
        return RAST_SKEL_SINK_CONTINUE;

    case 0x0004u: {
        int16_t next = (int16_t)skel->step2 - 4;
        skel->step2 = (uint16_t)next;
        if (next >= 0)
            return RAST_SKEL_SINK_CONTINUE;

        skel->action1 = RAST_SKEL_GROUND_MOVE;
        skel->action2 = 0;
        skel->step1 = 0;
        skel->step2 = 0;
        return RAST_SKEL_SINK_RETURN_TO_GROUND;
    }

    default:
        return RAST_SKEL_SINK_CONTINUE;
    }
}
