/*
 CeimGS - Symplegades runtime

 Bind native Symplegades behavior to resident object state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_symplegades_runtime.h"
#include "../enemies/rastan_resident_range.h"

static const uint16_t kStateHandlers[5] = {
    0xEC66, 0xECCF, 0xED02, 0xED54, 0xED94
};

static const uint16_t kRoamSelectors[8] = {
    0, 0, 2, 2, 4, 4, 6, 6
};

static const uint16_t kCastSelectors[5] = {
    8, 10, 12, 14, 16
};

static const uint16_t kIntroShapes[12] = {
    0x0B12, 0x0B12, 0x0B12,
    0x0B13, 0x0B13, 0x0B13,
    0x0B14, 0x0B14, 0x0B14,
    0x0B15, 0x0B15, 0x0B15
};

static const int16_t kBoltVxLeft[5]  = { -6, -5, -4, -2,  0 };
static const int16_t kBoltVxRight[5] = {  6,  5,  4,  2,  0 };
static const int16_t kBoltVy[5]      = {  0, -4, -8, -10, -12 };

static const uint16_t kRenderPlans[9][5] = {
    {0x0B03,0x0B05,0x0B0B,0x0B0E,0xFFFF},
    {0x0B03,0x0B05,0x0B0B,0x0B0F,0xFFFF},
    {0x0B03,0x0B05,0x0B0C,0x0B10,0xFFFF},
    {0x0B03,0x0B05,0x0B0D,0x0B11,0xFFFF},
    {0x0B03,0x0B06,0x0B04,0xFFFF,0xFFFF},
    {0x0B03,0x0B07,0x0B04,0xFFFF,0xFFFF},
    {0x0B03,0x0B08,0x0B04,0xFFFF,0xFFFF},
    {0x0B03,0x0B09,0x0B04,0xFFFF,0xFFFF},
    {0x0B03,0x0B0A,0x0B04,0xFFFF,0xFFFF}
};

static const uint16_t kBoltShapes[4] = {
    0x0B16, 0x0B17, 0x0B18, 0x0B16
};


static void face_player(RastanDcbView *boss, int16_t playerX)
{
    if ((uint16_t)playerX >= (uint16_t)boss->x)
    {
        boss->xtra1 = 0x0002u;
        boss->face = 0x8000u;
    }
    else
    {
        boss->xtra1 = 0xFFFEu;
        boss->face = 0x0000u;
    }
}

static void init_bolts(
    const RastanDcbView *boss,
    RastanSymBoltState *bolts)
{
    const bool right = (boss->face & 0x8000u) != 0;
    const int16_t *vx = right ? kBoltVxRight : kBoltVxLeft;
    const int16_t originX = (int16_t)(boss->x + (right ? 6 : -6));
    const int16_t originY = (int16_t)(boss->y + 16);

    for (uint16_t i = 0; i < RAST_SYMPLEGADES_BOLT_COUNT; ++i)
    {
        bolts->bolt[i].x = (int16_t)(originX + 2 * vx[i]);
        bolts->bolt[i].y = (int16_t)(originY + 2 * kBoltVy[i]);
        bolts->bolt[i].active = true;
    }
    bolts->activeTicks = 50;
    bolts->faceAtSpawn = boss->face;
}

RastanDcbIndex Rastan_SymplegadesConstruct(
    int16_t spawnX,
    int16_t incomingY)
{
    /* $EC16: TYA / SEC / SBC #$0027 before allocator $3807. */
    const int16_t spawnY = (int16_t)(incomingY - 39);
    RastanDcbIndex dcb = Rastan_DcbAlloc(RAST_DCB_SYMPLEGADES, spawnX, spawnY);
    RastanDcbView v = Rastan_DcbRead(dcb);

    v.shapeSet = 2;
    v.life = RAST_SYMPLEGADES_LIFE;
    v.timer = 0;
    v.action1 = RAST_SYM_INTRO;
    v.step1 = 0;
    v.action2 = 0;
    v.step2 = 0;
    v.xtra1 = 0xFFFEu;
    v.face = 0;
    v.xtra2 = 0xFFFFu;

    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

uint16_t Rastan_SymplegadesHandlerAddress(uint16_t action1)
{
    if ((action1 & 1u) != 0u || action1 > RAST_SYM_TELEPORT)
        return 0;
    return kStateHandlers[action1 >> 1];
}


void Rastan_SymplegadesApplyRoamGroundResult(
    RastanDcbView *boss,
    RastanSymRoamGroundResult result)
{
    /*
     * $EC66 calls resident $A2C9 with XTRA1 EOR $8000.
     * Returned value 1 advances X; every other value takes the reversal path.
     */
    if (result == RAST_SYM_ROAM_ADVANCE)
    {
        boss->x = (int16_t)(boss->x + (int16_t)boss->xtra1);
        return;
    }

    boss->xtra1 = (uint16_t)(-(int16_t)boss->xtra1);
    boss->face = ((int16_t)boss->xtra1 < 0) ? 0x0000u : 0x8000u;
}

uint16_t Rastan_SymplegadesAdvanceRoamFrame(RastanDcbView *boss)
{
    /*
     * $ECA4 uses the pre-increment STEP1 value as the table index.
     * Values 0..7 form an eight-update cycle, then STEP1 wraps to zero.
     */
    uint16_t i = boss->step1 & 7u;
    uint16_t selector = kRoamSelectors[i];

    boss->step1 = (uint16_t)(i + 1u);
    if (boss->step1 >= 8u)
        boss->step1 = 0;

    return selector;
}

void Rastan_SymplegadesUpdateFacingEF34(
    RastanDcbView *boss,
    int16_t playerX,
    bool rngOneIn32)
{
    int32_t dx = (int32_t)(uint16_t)playerX - (uint16_t)boss->x;

    /*
     * $EF34:
     *   -48 <= dx < 0 -> face left
     *    0 <= dx < 48 -> face right
     *   otherwise      -> face by XTRA1 movement direction
     */
    if (dx < 0 && dx >= -48)
    {
        boss->face = 0x0000u;
    }
    else if (dx >= 0 && dx < 48)
    {
        boss->face = 0x8000u;
    }
    else
    {
        boss->face = ((int16_t)boss->xtra1 < 0) ? 0x0000u : 0x8000u;
    }

    /*
     * Shipping calls RNG and tests AND #$001F. Only zero (1/32) rewrites
     * XTRA1 and FACE toward the player's current X.
     */
    if (rngOneIn32)
        face_player(boss, playerX);
}

RastanSymRenderPlan Rastan_SymplegadesBuildRenderPlan(
    uint16_t selectorByteOffset,
    uint16_t face)
{
    RastanSymRenderPlan plan = {{0, 0, 0, 0}, 0};
    uint16_t index;

    if ((selectorByteOffset & 1u) != 0u || selectorByteOffset > 16u)
        return plan;

    index = selectorByteOffset >> 1;
    for (uint16_t i = 0; i < 5u; ++i)
    {
        uint16_t shape = kRenderPlans[index][i];
        if (shape == 0xFFFFu)
            break;
        if (plan.count < 4u)
            plan.shape[plan.count++] = (uint16_t)(shape | face);
    }
    return plan;
}

uint16_t Rastan_SymplegadesTeleportRenderSelector(
    const RastanDcbView *boss)
{
    return kRoamSelectors[boss->step1 & 7u];
}

uint16_t Rastan_SymplegadesBoltShape(uint16_t frameCounter)
{
    return kBoltShapes[frameCounter & 3u];
}

void Rastan_SymplegadesApplyBoltCollision(
    RastanSymBolt *bolt,
    uint16_t collisionReturn)
{
    /*
     * $F041: BIT #$4000; nonzero writes $FFFF into the shipping bolt-X slot.
     */
    if ((collisionReturn & 0x4000u) != 0u)
    {
        bolt->x = -1;
        bolt->active = false;
    }
}

RastanSymCycleEvent Rastan_SymplegadesTickCycle(
    RastanDcbView *boss,
    RastanSymBoltState *bolts)
{
    /*
     * $EF87 runs before Action1 dispatch on every boss update.
     *
     * XTRA2 nonzero:
     *   DEC XTRA2
     *   if pre-DEC == 5 -> enter CAST, seed five bolts
     *
     * XTRA2 zero:
     *   execute active five-bolt update; 50-update counter then reloads 60.
     */
    if (boss->xtra2 != 0u)
    {
        uint16_t old = boss->xtra2;
        boss->xtra2 = (uint16_t)(old - 1u);

        /* $EF87 DEC memory preserves A: CMP005 compares the old value. */
        if (old == 5u)
        {
            boss->action1 = RAST_SYM_CAST;
            boss->step2 = 0;
            init_bolts(boss, bolts);
            return RAST_SYM_CYCLE_CAST_STARTED;
        }
        return RAST_SYM_CYCLE_NONE;
    }

    /* $F050 DEC is unconditional; only the cast seed installs 50. */
    Rastan_SymplegadesAdvanceBolts(boss, bolts);

    if (--bolts->activeTicks == 0u)
    {
        boss->xtra2 = 60u;
        return RAST_SYM_CYCLE_VOLLEY_ENDED;
    }

    return RAST_SYM_CYCLE_VOLLEY_ACTIVE;
}

void Rastan_SymplegadesAdvanceBolts(
    const RastanDcbView *boss,
    RastanSymBoltState *bolts)
{
    /* A volley retains its launch direction even if the caster turns
     * or teleports. Do not select the velocity table from current FACE. */
    (void)boss;
    const int16_t *vx =
        (bolts->faceAtSpawn & 0x8000u) ? kBoltVxRight : kBoltVxLeft;

    for (uint16_t i = 0; i < RAST_SYMPLEGADES_BOLT_COUNT; ++i)
    {
        if (!bolts->bolt[i].active || (uint16_t)bolts->bolt[i].x >= 0x8000u)
            continue;

        bolts->bolt[i].x = (int16_t)(bolts->bolt[i].x + vx[i]);
        bolts->bolt[i].y = (int16_t)(bolts->bolt[i].y + kBoltVy[i]);
    }
}

bool Rastan_SymplegadesTryBeginTeleport(
    RastanDcbView *boss,
    int16_t playerX,
    uint16_t playerAction1)
{
    /* Released $F0A4 LDA $2C29 (absolute) reads PLAYER ACT1, not
     * the boss's indexed ACT1 lane. Airborne actions bypass this shift. */
    if (playerAction1 >= 7u)
        return false;

    if (Rastan_ModularAttackDistance(playerX, boss->x) >= 32u)
        return false;

    boss->xtra3 = 34u;
    boss->action1 = RAST_SYM_TELEPORT;
    return true;
}

RastanSymTeleportUpdate Rastan_SymplegadesAdvanceTeleport(
    RastanDcbView *boss,
    int16_t playerX,
    uint16_t frameCounter)
{
    /*
     * $ED94 freezes the common cast countdown around 6/7 while phasing:
     * after the pre-dispatch $EF87 tick produces XTRA2==6, restore 7.
     */
    /* Hold the spell countdown just above the cast threshold so the
     * pre-dispatch cycle cannot begin a new volley during this phase. */
    if (boss->xtra2 == 6u)
        boss->xtra2 = 7u;

    boss->xtra3 = (uint16_t)(boss->xtra3 - 1u);

    if (boss->xtra3 == 0u)
    {
        boss->action1 = RAST_SYM_ROAM;

        /*
         * Relocation is conditional at teleport completion: only if the player
         * is still within 32 X units. Boss X<128 moves +96; otherwise -96.
         */
        if (Rastan_ModularAttackDistance(playerX, boss->x) < 32u)
        {
            boss->x = (int16_t)(boss->x + (((uint16_t)boss->x < 128u) ? 96 : -96));
        }
        return RAST_SYM_TELEPORT_FINISHED;
    }

    face_player(boss, playerX);

    /* $EDF2..$EDFA: caller supplies DP44; its low bit controls flicker. */
    return (frameCounter & 1u)
        ? RAST_SYM_TELEPORT_CONTINUE_HIDDEN
        : RAST_SYM_TELEPORT_CONTINUE_VISIBLE;
}

bool Rastan_SymplegadesAdvanceCast(RastanDcbView *boss)
{
    /*
     * $ECCF: STEP2 0..4 select the five cast frames.
     * STEP2==5 resets Action2/STEP2 and returns to ROAM.
     */
    if (boss->step2 == 5u)
    {
        boss->step2 = 0;
        boss->action2 = 0;
        boss->action1 = RAST_SYM_ROAM;
        return true;
    }

    boss->step2 = (uint16_t)(boss->step2 + 1u);
    return false;
}

uint16_t Rastan_SymplegadesCastSelector(const RastanDcbView *boss)
{
    if (boss->step2 >= 5u)
        return 0;
    return kCastSelectors[boss->step2];
}

RastanSymIntroUpdate Rastan_SymplegadesAdvanceIntro(
    RastanDcbView *boss,
    uint16_t *shapeOut)
{
    /*
     * $ED02:
     *   STEP1 increments first.
     *   values 1..39 -> hold/return
     *   40..51 -> twelve rendered intro frames
     *   52 -> Action1 $06, STEP1=0, XTRA2=60, tail-enter FALL/LAND
     */
    boss->step1 = (uint16_t)(boss->step1 + 1u);

    if (boss->step1 < 40u)
        return RAST_SYM_INTRO_HOLD;

    if (boss->step1 >= 52u)
    {
        boss->action1 = RAST_SYM_FALL_LAND;
        boss->step1 = 0;
        boss->xtra2 = 60u;
        return RAST_SYM_INTRO_ENTER_FALL;
    }

    if (shapeOut)
        *shapeOut = kIntroShapes[boss->step1 - 40u];

    return RAST_SYM_INTRO_DRAW_FRAME;
}

void Rastan_SymplegadesApplyFallGround(
    RastanDcbView *boss,
    bool groundCarrySet,
    int16_t rawDp0E)
{
    if (groundCarrySet)
    {
        boss->action1 = RAST_SYM_ROAM;
        boss->step1 = 0;
        /* $ED74 CLC/SBC0027 includes borrow: subtract40. */
        boss->y = (int16_t)(
            (((uint16_t)(boss->y + rawDp0E + 4)) & 0xFFE0u) - 40);
    }
    else
    {
        boss->y = (int16_t)(boss->y + 6);
    }
}

RastanSymRawWork Rastan_SymplegadesBuildBodyWork(
    const RastanDcbView *boss)
{
    RastanSymRawWork w;
    w.baseX = boss->x;
    w.baseY = boss->y;
    w.word04 = -2;
    w.word06 = 3;
    w.word08 = -15;
    w.word0A = 20;
    w.damage = 8;
    w.secondary = 4;
    return w;
}

RastanSymRawWork Rastan_SymplegadesBuildBoltWork(
    const RastanSymBolt *bolt)
{
    RastanSymRawWork w;
    w.baseX = bolt->x;
    w.baseY = bolt->y;
    w.word04 = 1;
    w.word06 = -1;
    w.word08 = -1;
    w.word0A = -1;
    w.damage = 8;
    w.secondary = 0;
    return w;
}

RastanSymBodyHitOutcome Rastan_SymplegadesApplyAcceptedDamage(
    RastanDcbView *boss,
    uint16_t collisionReturn)
{
    uint16_t damage = collisionReturn & 0x00FFu;
    uint16_t oldLife;

    if (damage == 0u)
        return RAST_SYM_BODY_HIT_NONE;

    oldLife = boss->life;
    boss->life = (uint16_t)(oldLife - damage);

    if (damage >= oldLife)
        return RAST_SYM_BODY_HIT_KILLED;

    return RAST_SYM_BODY_HIT_SURVIVED;
}

uint16_t Rastan_SymplegadesKillScoreUnits(void)
{
    /* $EF10: LDA #$0096 / JSR $3498. */
    return 150u;
}

