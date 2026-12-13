/*
 CeimGS - Graton runtime

 Bind native Graton movement and attack routines to resident object state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_graton_runtime.h"
#include "../enemies/rastan_resident_range.h"

static const int16_t kHopUp[4]   = { -4, -3, -2, -1 };
static const int16_t kHopDown[4] = {  1,  2,  3,  4 };
static const int16_t kLeapUp[8]  = { -15, -13, -12, -10, -8, -6, -3, -1 };

static const uint16_t kThrustDescriptorIndex[9] = {
    6, 7, 8, 8, 8, 7, 7, 6, 6
};

static const uint16_t kIntroShapes[9] = {
    0x0903,0x0903,0x0903,
    0x0904,0x0904,0x0904,
    0x0905,0x0905,0x0905
};

/* $F2C8: 18 word selectors, each held for two updates by STEP2 & $003E. */
static const uint16_t kLongCycleSelectors[18] = {
    8,6,4,6,8,10,
    8,6,4,6,8,10,
    8,6,4,6,8,10
};

/* Warning shapes indexed by X=8,6,4,2,0 at $F46A+$0004. */
static const uint16_t kWarningShapes[5] = {
    0x0919,0x0919,0x0918,0x0917,0x0917
};

/* Three active fan patterns selected at $F3F8. Logical slot order = X 8..0. */
static const int16_t kKnifeDxLeft[5]   = { 0,-2,-4,-6,-8 };
static const int16_t kKnifeDxCenter[5] = { 4, 2, 0,-2,-4 };
static const int16_t kKnifeDxRight[5]  = { 8, 6, 4, 2, 0 };

static const uint16_t kKnifeShapeLeft[5] = {
    0x0918,0x0917,0x0917,0x0917,0x0917
};
static const uint16_t kKnifeShapeCenter[5] = {
    0x0919,0x0919,0x0918,0x0917,0x0917
};
static const uint16_t kKnifeShapeRight[5] = {
    0x0919,0x0919,0x0919,0x0919,0x0918
};

RastanDcbIndex Rastan_GratonConstruct(
    int16_t spawnX,
    int16_t incomingY)
{
    /* $EC1A: TYA / SEC / SBC #$0020 before allocator $3807. */
    const int16_t spawnY = (int16_t)(incomingY - 32);
    RastanDcbIndex dcb = Rastan_DcbAlloc(GRATON_DCB_TYPE, spawnX, spawnY);
    RastanDcbView v = Rastan_DcbRead(dcb);

    v.priority = GRATON_DRAW_PRIORITY;
    v.life = GRATON_INITIAL_LIFE;
    v.action1 = GRATON_INTRO;
    v.action2 = GRATON_ATTACK_SELECT;
    v.step1 = 0;
    v.step2 = 0;
    v.xtra1 = GRATON_INITIAL_SPEED;
    v.face = 0x8000u;

    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

void Rastan_GratonInitKnives(RastanGratonKnifeSystem *knives)
{
    knives->countdown = -1; /* shipping intro-disabled state */
    knives->centerX = 0;
    knives->warningY = 0;

    for (uint16_t i = 0; i < GRATON_KNIFE_COUNT; ++i)
    {
        knives->knife[i].x = 0;
        knives->knife[i].y = 0;
        knives->knife[i].active = false;
    }
}

RastanGratonAttackChoice Rastan_GratonChooseAttack(
    int16_t dx,
    int16_t dy,
    uint16_t closeRangeRandom,
    uint16_t longCycleRandom)
{
    if (Rastan_ModularAttackDistance(dx, 0) < 50u &&
        Rastan_ModularAttackDistance(dy, 0) < 50u &&
        (closeRangeRandom & 0x0007u) == 0u)
        return GRATON_CHOICE_THRUST;

    if ((longCycleRandom & 0x1730u) == 0u)
        return GRATON_CHOICE_LONG_CYCLE;

    return GRATON_CHOICE_NONE;
}

void Rastan_GratonBeginAttack(
    RastanDcbView *graton,
    RastanGratonAttackChoice choice)
{
    switch (choice)
    {
    case GRATON_CHOICE_THRUST:
        graton->action1 = GRATON_ATTACK_STAND;
        graton->action2 = GRATON_HALBERD_THRUST;
        graton->step2 = 0;
        break;

    case GRATON_CHOICE_LONG_CYCLE:
        graton->action1 = GRATON_ATTACK_STAND;
        graton->action2 = GRATON_HALBERD_RAISE_CYCLE;
        graton->step2 = 0;
        break;

    case GRATON_CHOICE_NONE:
    default:
        break;
    }
}

bool Rastan_GratonAdvanceThrust(RastanDcbView *graton)
{
    /*
     * Shipping thrust has nine authored collision-active steps 0..8.
     * Step 9 terminates before the dedicated halberd collision call.
     */
    if (graton->step2 >= 9u)
    {
        graton->step2 = 0;
        graton->action2 = GRATON_ATTACK_SELECT;
        graton->action1 = GRATON_PURSUE;
        return true;
    }

    graton->step2 = (uint16_t)(graton->step2 + 1u);
    return false;
}

uint16_t Rastan_GratonThrustDescriptorIndex(uint16_t step)
{
    if (step >= 9u)
        return 0;
    return kThrustDescriptorIndex[step];
}


bool Rastan_GratonAdvanceLongCycle(RastanDcbView *graton)
{
    /*
     * $EEE6:
     *   A = old STEP2
     *   ++STEP2
     *   A &= $003E
     *   if A == $0024 -> terminate
     *
     * Thus old STEP2 0..35 are the 36 active/rendered updates.
     */
    uint16_t old = graton->step2;
    graton->step2 = (uint16_t)(old + 1u);

    if ((old & 0x003Eu) == 0x0024u)
    {
        graton->step2 = 0;
        graton->action2 = GRATON_ATTACK_SELECT;
        graton->action1 = GRATON_PURSUE;
        return true;
    }

    return false;
}

uint16_t Rastan_GratonLongCycleSelector(const RastanDcbView *graton)
{
    uint16_t old = graton->step2;
    uint16_t byteOffset = old & 0x003Eu;
    uint16_t index = byteOffset >> 1;

    if (index >= 18u)
        return 0;
    return kLongCycleSelectors[index];
}

RastanGratonIntroUpdate Rastan_GratonAdvanceIntro(
    RastanDcbView *graton,
    RastanGratonKnifeSystem *knives,
    int16_t screenX,
    uint16_t *shapeOut)
{
    /*
     * $EE7A increments STEP1 first, subtracts 40, and:
     *   <0     -> suppressed intro update
     *   0..8   -> draw one of nine authored full-body frames
     *   >=9    -> enter PURSUE, knife countdown 100, centerX=screenX+64
     *
     * Starting from STEP1=0:
     *   updates 1..39 hold
     *   updates 40..48 draw
     *   update 49 transitions.
     */
    graton->step1 = (uint16_t)(graton->step1 + 1u);

    if (graton->step1 < 40u)
        return GRATON_INTRO_HOLD;

    if (graton->step1 < 49u)
    {
        if (shapeOut)
            *shapeOut = kIntroShapes[graton->step1 - 40u];
        return GRATON_INTRO_DRAW;
    }

    graton->action1 = GRATON_PURSUE;
    graton->step1 = 0;
    knives->countdown = GRATON_KNIFE_PERIOD;
    knives->centerX = (int16_t)(screenX + 64);
    return GRATON_INTRO_FINISHED;
}

RastanGratonHitOutcome Rastan_GratonApplyAcceptedDamage(
    RastanDcbView *graton,
    uint16_t collisionReturn)
{
    uint16_t damage = collisionReturn & 0x00FFu;
    uint16_t oldLife;

    if (damage == 0u)
        return GRATON_HIT_NONE;

    oldLife = graton->life;
    graton->life = (uint16_t)(oldLife - damage);

    if (damage >= oldLife)
        return GRATON_HIT_KILLED;

    return GRATON_HIT_SURVIVED;
}

uint16_t Rastan_GratonKillScoreUnits(void)
{
    /* $F35D: LDA #$0032 / JSR $3498. */
    return 50u;
}

void Rastan_GratonAdvanceHopUp(RastanDcbView *graton)
{
    uint16_t i = graton->step1;

    if (i >= 4u)
    {
        graton->step1 = 0;
        graton->action1 = GRATON_HOP_DOWN;
        return;
    }

    graton->y = (int16_t)(graton->y + kHopUp[i]);
    graton->x = (int16_t)(graton->x + 2 * (int16_t)graton->xtra1);
    graton->step1 = (uint16_t)(i + 1u);
}

void Rastan_GratonAdvanceHopDown(RastanDcbView *graton)
{
    uint16_t i = graton->step1;

    if (i >= 4u)
    {
        graton->step1 = 0;
        graton->action1 = GRATON_PURSUE;
        return;
    }

    graton->y = (int16_t)(graton->y + kHopDown[i]);
    graton->x = (int16_t)(graton->x + 2 * (int16_t)graton->xtra1);
    graton->step1 = (uint16_t)(i + 1u);
}

void Rastan_GratonAdvanceLeapUp(RastanDcbView *graton)
{
    uint16_t i = graton->step1;

    if (i >= 8u)
    {
        graton->step1 = 0;
        graton->action1 = GRATON_PURSUE;
        return;
    }

    graton->y = (int16_t)(graton->y + kLeapUp[i]);
    /* Released $EE42-$EE5C has no horizontal position write. */
    graton->step1 = (uint16_t)(i + 1u);
}

void Rastan_GratonApplyFallGround(
    RastanDcbView *graton,
    bool groundCarrySet,
    int16_t rawDp0E)
{
    if (!groundCarrySet)
    {
        graton->y = (int16_t)(graton->y + 6);
        return;
    }

    graton->action1 = GRATON_PURSUE;
    graton->step1 = 0;

    /* $EE02: CLC before SBC #$0020 includes the borrow: subtract 33. */
    graton->y = (int16_t)(
        (((uint16_t)(graton->y + rawDp0E + 4)) & 0xFFE0u) - 33);
}

void Rastan_GratonActivateKnifeSlots(
    RastanGratonKnifeSystem *knives)
{
    /*
     * $F38D..$F39F copies private EC02/EC04 into all five X/Y slots.
     * All five therefore begin the active drop from the same center/Y.
     */
    for (uint16_t i = 0; i < GRATON_KNIFE_COUNT; ++i)
    {
        knives->knife[i].x = knives->centerX;
        knives->knife[i].y = knives->warningY;
        knives->knife[i].active = true;
    }
}

/* The warning sprites jitter around the stored center using separate
 * random samples. Their display coordinates are not the initial positions
 * of the five active knives. */
void Rastan_GratonBuildWarningDraws(
    RastanGratonKnifeSystem *knives,
    const uint16_t rngWord[GRATON_KNIFE_COUNT],
    RastanGratonKnifeWarningDraw out[GRATON_KNIFE_COUNT])
{
    for (uint16_t i = 0; i < GRATON_KNIFE_COUNT; ++i)
    {
        uint16_t r = rngWord[i];

        /*
         * $F3CB..$F3F3:
         *   drawY = warningY + (rng low nibble) - 7
         *   drawX = centerX  + (rng high-byte low 3 bits) - 3
         */
        out[i].y = (int16_t)(knives->warningY + (r & 0x000Fu) - 7);
        out[i].x = (int16_t)(knives->centerX + ((r >> 8) & 0x0007u) - 3);
        out[i].shape = kWarningShapes[i];
    }
}

/* The knife fan is chosen from the stored drop center relative to
 * the viewport, not from the boss's facing or the player's current
 * position. Near an edge it spreads back toward the arena. */
static uint16_t fan_kind(const RastanGratonKnifeSystem *knives, int16_t screenX)
{
    /*
     * $F3F8:
     *   if centerX > screenX+80 -> leftward fan
     *   else if centerX > screenX+48 -> centered fan
     *   else -> rightward fan
     */
    if ((uint16_t)knives->centerX > (uint16_t)((uint16_t)screenX + 80u))
        return 0u;
    if ((uint16_t)knives->centerX > (uint16_t)((uint16_t)screenX + 48u))
        return 1u;
    return 2u;
}

int16_t Rastan_GratonKnifeDxForSlot(
    const RastanGratonKnifeSystem *knives,
    int16_t screenX,
    uint16_t slot)
{
    if (slot >= GRATON_KNIFE_COUNT)
        return 0;

    switch (fan_kind(knives, screenX))
    {
    case 0: return kKnifeDxLeft[slot];
    case 1: return kKnifeDxCenter[slot];
    default:return kKnifeDxRight[slot];
    }
}

uint16_t Rastan_GratonKnifeShapeForSlot(
    const RastanGratonKnifeSystem *knives,
    int16_t screenX,
    uint16_t slot)
{
    if (slot >= GRATON_KNIFE_COUNT)
        return 0;

    switch (fan_kind(knives, screenX))
    {
    case 0: return kKnifeShapeLeft[slot];
    case 1: return kKnifeShapeCenter[slot];
    default:return kKnifeShapeRight[slot];
    }
}

/* $F3A2-$F3C2 compares (EC02-64) modulo 16 bits to raw DP6E,
 * rather than comparing EC02 against a signed host target. */
void Rastan_GratonTrackKnifeWarning(
    RastanGratonKnifeSystem *knives, int16_t screenX, int16_t rawDp70)
{
    const uint16_t relative = (uint16_t)((uint16_t)knives->centerX - 64u);
    const uint16_t screen = (uint16_t)screenX;
    knives->warningY = (int16_t)((uint16_t)rawDp70 + 10u);
    if (relative < screen)
        knives->centerX = (int16_t)((uint16_t)knives->centerX + 2u);
    else if (relative > screen)
        knives->centerX = (int16_t)((uint16_t)knives->centerX - 2u);
}

RastanGratonKnifePhase Rastan_GratonTickKnives(
    RastanGratonKnifeSystem *knives,
    int16_t screenX,
    int16_t rawDp70)
{
    if (knives->countdown < 0)
        return GRATON_KNIVES_DISABLED;

    if (knives->countdown > 0)
    {
        --knives->countdown;

        if (knives->countdown == 0)
        {
            Rastan_GratonActivateKnifeSlots(knives);
            /* Shipping falls through into the active loop in this same update. */
        } else {
            /*
             * Warning phase `$F3A3`:
             *   EC04 = raw DP $70 + 10
             *   EC02 tracks raw DP $6E + 64 by 2 units/update.
             */
            Rastan_GratonTrackKnifeWarning(knives, screenX, rawDp70);

            return GRATON_KNIVES_WARNING;
        }
    }

    for (uint16_t i = 0; i < GRATON_KNIFE_COUNT; ++i)
    {
        if (!knives->knife[i].active)
            continue;

        knives->knife[i].x = (int16_t)(
            knives->knife[i].x +
            Rastan_GratonKnifeDxForSlot(knives, screenX, i));
        knives->knife[i].y =
            (int16_t)(knives->knife[i].y + GRATON_KNIFE_FALL_DY);
    }

    /* Logical slot order is X=8,6,4,2,0; EC10 is the last slot. */
    if (knives->knife[GRATON_KNIFE_COUNT - 1u].active &&
        (uint16_t)knives->knife[GRATON_KNIFE_COUNT - 1u].y >= 0x0180u) {
        knives->countdown = GRATON_KNIFE_PERIOD;
        for (uint16_t i = 0; i < GRATON_KNIFE_COUNT; ++i)
            knives->knife[i].active = false;
        return GRATON_KNIVES_RESET;
    }

    return GRATON_KNIVES_ACTIVE;
}
