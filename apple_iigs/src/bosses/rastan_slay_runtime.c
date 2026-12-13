/*
 CeimGS - Slay runtime

 Bind Slay behavior to resident object state and game services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_slay_runtime.h"

static const uint16_t kAction1Handlers[12] = {
    0xECAE, 0xECC0, 0xEDB3, 0xEE05,
    0xEE65, 0xEEAB, 0xEEFD, 0xECB7,
    0xEF5C, 0xEF94, 0xEFEB, 0xF02A
};

static const int16_t kChannelCenter[4] = {
    50, 94, 162, 206
};

static const int16_t kOrbVx[3] = { -1, 0, 1 };
static const int16_t kOrbVy[3] = {  6, 4, 6 };
static const uint16_t kOrbShapes[3] = { 0x0A19, 0x0A1A, 0x0A1B };

static const int16_t kAscend6[6] = {
    -18,-15,-12,-9,-6,-3
};
static const int16_t kDescend6[6] = {
    3,6,9,12,15,18
};
static const int16_t kStrongAscent8[8] = {
    -15,-13,-11,-9,-7,-5,-3,-1
};

static const uint16_t kIntroShapes[9] = {
    0x0A16,0x0A16,0x0A16,
    0x0A17,0x0A17,0x0A17,
    0x0A18,0x0A18,0x0A18
};

static const uint16_t kTakeoffSelectors[4] = {
    0x000A,0x000C,0x000E,0x0010
};

static const uint16_t kFlightSelectors[4] = {
    0x0012,0x0014,0x0016,0x0018
};

static uint16_t abs_delta16(int16_t a)
{
    int32_t d = a;
    if (d < 0)
        d = -d;
    return (uint16_t)d;
}

RastanDcbIndex Rastan_SlayConstruct(
    int16_t spawnX,
    int16_t incomingY)
{
    /* $EC38: TYA / CLC / SBC #$001A => incomingY - 27. */
    const int16_t spawnY = (int16_t)(incomingY - 27);
    RastanDcbIndex dcb = Rastan_DcbAlloc(SLAY_DCB_TYPE, spawnX, spawnY);
    RastanDcbView v = Rastan_DcbRead(dcb);

    v.shapeSet = SLAY_SHAPE_SET;
    v.life = SLAY_INITIAL_LIFE;
    v.timer = 0;
    v.action1 = SLAY_INTRO;
    v.step1 = 0;
    v.action2 = 0;
    v.step2 = 0;
    v.xtra1 = (uint16_t)(int16_t)SLAY_INITIAL_SPEED;
    v.face = 0;

    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

uint16_t Rastan_SlayHandlerAddress(uint16_t action1)
{
    if ((action1 & 1u) != 0u || action1 > SLAY_SWOOP)
        return 0;
    return kAction1Handlers[action1 >> 1];
}

void Rastan_SlayInitOrbs(RastanSlayOrbSystem *orbs)
{
    for (uint16_t c = 0; c < SLAY_ORB_CHANNELS; ++c)
    {
        orbs->timer[c] = -1;

        for (uint16_t i = 0; i < SLAY_ORBS_PER_CHANNEL; ++i)
        {
            orbs->orb[c][i].x = -1;
            orbs->orb[c][i].y = -1;
            orbs->orb[c][i].active = false;
        }
    }

    orbs->shapePhase = 0;
}


void Rastan_SlayAdvanceAscend6(RastanDcbView *slay)
{
    uint16_t i = slay->step1;

    if (i >= 6u)
    {
        slay->action1 = SLAY_FLIGHT_DESCEND_6;
        slay->step1 = 0;
        return;
    }

    slay->y = (int16_t)(slay->y + kAscend6[i]);
    slay->x = (int16_t)(slay->x + 2 * (int16_t)slay->xtra1);
    slay->step1 = (uint16_t)(i + 1u);
}

void Rastan_SlayAdvanceDescend6(RastanDcbView *slay)
{
    uint16_t i = slay->step1;

    if (i >= 6u)
    {
        slay->action1 = SLAY_PURSUE;
        slay->step1 = 0;
        slay->face = ((int16_t)slay->xtra1 < 0) ? 0x0000u : 0x8000u;
        return;
    }

    slay->y = (int16_t)(slay->y + kDescend6[i]);
    slay->x = (int16_t)(slay->x + 2 * (int16_t)slay->xtra1);
    slay->step1 = (uint16_t)(i + 1u);
}

void Rastan_SlayAdvanceStrongAscent8(RastanDcbView *slay)
{
    uint16_t i = slay->step1;

    if (i >= 8u)
    {
        slay->action1 = SLAY_PURSUE;
        slay->step1 = 0;
        return;
    }

    slay->y = (int16_t)(slay->y + kStrongAscent8[i]);
    slay->step1 = (uint16_t)(i + 1u);
    slay->face = ((int16_t)slay->xtra1 < 0) ? 0x0000u : 0x8000u;
}

void Rastan_SlayApplyFallGround(
    RastanDcbView *slay,
    bool groundCarrySet,
    int16_t rawDp0E)
{
    if (!groundCarrySet)
    {
        slay->y = (int16_t)(slay->y + 6);
        return;
    }

    slay->action1 = SLAY_PURSUE;
    slay->step1 = 0;
    /* $EE85 CLC / SBC #$001A subtracts27, including the incoming borrow. */
    slay->y = (int16_t)(
        (((uint16_t)(slay->y + rawDp0E + 4)) & 0xFFE0u) - 27);
}

RastanSlayStateUpdate Rastan_SlayAdvanceIntro(
    RastanDcbView *slay,
    RastanSlayOrbSystem *orbs,
    const uint16_t rngWord[SLAY_ORB_CHANNELS],
    uint16_t *shapeOut)
{
    /*
     * `$EEFD` increments STEP1, subtracts 40, and:
     *   <0   -> hold
     *   0..8 -> draw nine full-body frames
     *   >=9  -> enter PURSUE and initialize all four orb timers
     *
     * Therefore starting from STEP1=0:
     * 1..39 hold, 40..48 draw, 49 transition.
     */
    slay->step1 = (uint16_t)(slay->step1 + 1u);

    if (slay->step1 < 40u)
        return SLAY_STATE_CONTINUE;

    if (slay->step1 < 49u)
    {
        if (shapeOut)
            *shapeOut = kIntroShapes[slay->step1 - 40u];
        return SLAY_STATE_CONTINUE;
    }

    slay->action1 = SLAY_PURSUE;
    slay->step1 = 0;

    for (uint16_t c = 0; c < SLAY_ORB_CHANNELS; ++c)
        orbs->timer[c] = (int16_t)((rngWord[c] & 0x007Fu) + 0x0050u);

    return SLAY_STATE_TRANSITION;
}

uint16_t Rastan_SlayAdvanceTakeoff(RastanDcbView *slay)
{
    /*
     * `$EF5C`: selector is `(old STEP1 & 6)>>1`, then STEP1 increments.
     * At STEP1==8 it enters CLIMB and clears STEP1.
     * No Y motion occurs in this state.
     */
    uint16_t old = slay->step1;
    uint16_t selector = kTakeoffSelectors[(old & 6u) >> 1];

    slay->step1 = (uint16_t)(old + 1u);
    if (slay->step1 == 8u)
    {
        slay->action1 = SLAY_CLIMB_TO_HOVER;
        slay->step1 = 0;
    }

    return selector;
}

uint16_t Rastan_SlayAdvanceClimb(
    RastanDcbView *slay,
    uint16_t rngWord)
{
    uint16_t old = slay->step1;
    uint16_t selector = kFlightSelectors[old & 3u];

    slay->step1 = (uint16_t)(old + 1u);
    if (slay->step1 == 4u)
        slay->step1 = 0;

    slay->y = (int16_t)(slay->y - 6);

    /*
     * `$EFC1`: continue climb while post-move Y >= $0148.
     * Once Y < $0148, enter HOVER with a 20..51 tick hold.
     */
    if ((uint16_t)slay->y < 0x0148u)
    {
        slay->action1 = SLAY_HOVER;
        slay->xtra2 = (uint16_t)((rngWord & 0x001Fu) + 20u);
    }

    return selector;
}

RastanSlayStateUpdate Rastan_SlayAdvanceHover(
    RastanDcbView *slay,
    RastanSlaySwoopTarget *target,
    int16_t playerX,
    int16_t playerY)
{
    uint16_t old = slay->step1;

    slay->step1 = (uint16_t)(old + 1u);
    if (slay->step1 == 4u)
        slay->step1 = 0;

    /* $F00D DEC is unconditional; raw zero wraps to FFFF. */
    slay->xtra2 = (uint16_t)(slay->xtra2 - 1u);

    if (slay->xtra2 != 0u)
        return SLAY_STATE_CONTINUE;

    /*
     * `$F00C`: capture Rastan's current X/Y at hover completion.
     * The shipping stores these in two class-local DCB scratch lanes.
     */
    target->x = playerX;
    target->y = playerY;
    /* $F018-$F023 also publishes the capture into the actual DCB lanes.
     * Live X/Y still drive swoop motion, as established in T.12. */
    slay->xtra2 = (uint16_t)playerX;
    slay->xtra3 = (uint16_t)playerY;
    slay->action1 = SLAY_SWOOP;
    return SLAY_STATE_TRANSITION;
}

/* Swoop is live pursuit rather than a ballistic launch toward the
 * coordinates captured at the end of hover. Keep that capture in the
 * native lanes, but steer and test completion against current player X/Y. */
RastanSlayStateUpdate Rastan_SlayAdvanceSwoop(
    RastanDcbView *slay,
    int16_t playerX,
    int16_t playerY)
{
    uint16_t dy = (uint16_t)((uint16_t)playerY - (uint16_t)slay->y);
    uint16_t old = slay->step1;

    slay->step1 = (uint16_t)(old + 1u);
    if (slay->step1 == 4u)
        slay->step1 = 0;

    /*
     * `$F047` reads live slot0 $2EF9, not the capture stored at $F020.
     * SEC/SBC and BCC keep the unsigned/no-borrow path; move 1/8 of
     * the current vertical difference downward.
     */
    if ((uint16_t)playerY >= (uint16_t)slay->y)
        slay->y = (int16_t)(slay->y + (dy >> 3));

    /*
     * `$F05E`: refresh horizontal direction toward current player X.
     * `$F063`: X += 2*XTRA1.
     */
    if ((uint16_t)playerX >= (uint16_t)slay->x)
    {
        slay->xtra1 = 2u;
        slay->face = 0x8000u;
    }
    else
    {
        slay->xtra1 = (uint16_t)(int16_t)-2;
        slay->face = 0x0000u;
    }

    slay->x = (int16_t)(slay->x + 2 * (int16_t)slay->xtra1);

    /*
     * `$F06F` compares the moved X against live slot0 $2E81, not $F017 capture.
     */
    {
        int32_t dx = (int16_t)((uint16_t)slay->x - (uint16_t)playerX);
        if (dx < 0)
            dx = -dx;

        if (dx < 8)
        {
            slay->action1 = SLAY_FALL_LAND;
            slay->step1 = 0;
            return SLAY_STATE_TRANSITION;
        }
    }

    return SLAY_STATE_CONTINUE;
}

RastanSlayHitOutcome Rastan_SlayApplyAcceptedDamage(
    RastanDcbView *slay,
    uint16_t collisionReturn)
{
    uint16_t damage = collisionReturn & 0x00FFu;
    uint16_t oldLife;

    if (damage == 0u)
        return SLAY_HIT_NONE;

    oldLife = slay->life;
    slay->life = (uint16_t)(oldLife - damage);

    if (damage >= oldLife)
        return SLAY_HIT_KILLED;

    return SLAY_HIT_SURVIVED;
}

uint16_t Rastan_SlayKillScoreUnits(void)
{
    /* `$F3A9`: LDA #$0064 / JSR $3498. */
    return 100u;
}

RastanSlaySwordChoice Rastan_SlayChooseSword(
    int16_t dx,
    int16_t dy,
    uint16_t rngWord)
{
    /*
     * `$F185`: close-range selection is deterministic once both strict
     * distance tests pass. RNG bit 15 chooses ground-vs-air attack base.
     */
    if (abs_delta16(dx) >= 25u || abs_delta16(dy) >= 50u)
        return SLAY_SWORD_NONE;

    return (rngWord & 0x8000u)
        ? SLAY_SWORD_AIR_BASE
        : SLAY_SWORD_GROUND_BASE;
}

void Rastan_SlayBeginSword(
    RastanDcbView *slay,
    RastanSlaySwordChoice choice)
{
    if (choice == SLAY_SWORD_NONE)
        return;

    slay->action2 = 0x0002u;
    slay->step2 = 0;

    if (choice == SLAY_SWORD_AIR_BASE)
    {
        slay->action1 = SLAY_AIR_ATTACK_BASE;
        slay->xtra4 = 10u;
        slay->y = (int16_t)(slay->y + 10);
    }
}

bool Rastan_SlayAdvanceSword(RastanDcbView *slay)
{
    /*
     * Four authored steps. Step 3 is the only live sword collision frame.
     * Completion after step 3 clears Action2/STEP2.
     */
    if (slay->step2 >= 4u)
    {
        slay->step2 = 0;
        slay->action2 = 0;
        return true;
    }

    slay->step2 = (uint16_t)(slay->step2 + 1u);
    return false;
}

bool Rastan_SlaySwordCollisionActive(const RastanDcbView *slay)
{
    return slay->action2 == 0x0002u && slay->step2 == 3u;
}

/* Each of four independent countdowns seeds a three-orb group at its
 * authored horizontal center. These are boss-private projectile records,
 * not twelve additional allocations from the common DCB store. */
static void spawn_channel(
    RastanSlayOrbSystem *orbs,
    uint16_t channel,
    uint16_t rngWord)
{
    for (uint16_t i = 0; i < SLAY_ORBS_PER_CHANNEL; ++i)
    {
        orbs->orb[channel][i].x = kChannelCenter[channel];
        orbs->orb[channel][i].y = 0x0158;
        orbs->orb[channel][i].active = true;
    }

    orbs->timer[channel] = (int16_t)((rngWord & 0x007Fu) + 0x0050u);
}

void Rastan_SlayTickOrbTimers(
    RastanSlayOrbSystem *orbs,
    const uint16_t rngWord[SLAY_ORB_CHANNELS])
{
    /*
     * `$F41F` walks all four timers every boss tick. A timer transition to
     * zero seeds its three-orb group, reloads immediately, and the same boss
     * update continues into the active-orb loop.
     */
    for (uint16_t c = 0; c < SLAY_ORB_CHANNELS; ++c)
    {
        --orbs->timer[c];

        if (orbs->timer[c] == 0)
            spawn_channel(orbs, c, rngWord[c]);
    }

    /* `$F454..$F468`: one global shape phase, 0/2/4 byte offsets. */
    orbs->shapePhase = (uint16_t)(orbs->shapePhase + 1u);
    if (orbs->shapePhase >= 3u)
        orbs->shapePhase = 0;
}

void Rastan_SlayAdvanceOrbs(RastanSlayOrbSystem *orbs)
{
    for (uint16_t c = 0; c < SLAY_ORB_CHANNELS; ++c)
    {
        for (uint16_t i = 0; i < SLAY_ORBS_PER_CHANNEL; ++i)
        {
            RastanSlayOrb *orb = &orbs->orb[c][i];

            if (!orb->active || (uint16_t)orb->x >= 0x8000u)
                continue;

            /*
             * Shipping collision is submitted before this movement update.
             */
            orb->x = (int16_t)(orb->x + kOrbVx[i]);
            orb->y = (int16_t)(orb->y + kOrbVy[i]);

            if ((uint16_t)orb->y >= 0x0200u)
            {
                orb->x = -1;
                orb->active = false;
            }
        }
    }
}

uint16_t Rastan_SlayOrbShape(const RastanSlayOrbSystem *orbs)
{
    return kOrbShapes[orbs->shapePhase % 3u];
}

