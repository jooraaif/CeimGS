/*
 CeimGS - Resident ground warrior runtime

 Native movement, attack and animation state progression.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_resident_ground_warriors_runtime.h"

static const int16_t kLeapRise[4]  = { -4, -3, -2, -1 };
static const int16_t kLeapFall[4]  = {  1,  2,  3,  4 };
static const int16_t kStepUp[5]    = { -6, -6, -6, -6, -8 };
static const int16_t kStepSettle[4]= { -4, -2, -1, -1 };
static const int16_t kSwordJumpY[9]= { -16,-10,-6,-3,0,3,6,10,16 };

static uint16_t attack_abs_delta16(int16_t a, int16_t b)
{
    /* $A080/$A69F use BPL on the 16-bit subtraction result. */
    const uint16_t d = (uint16_t)((uint16_t)a - (uint16_t)b);
    return (d & 0x8000u) != 0u ? (uint16_t)(0u - d) : d;
}

bool Rastan_GroundWarriorAttackInRange(
    const RastanDcbView *actor, int16_t playerX, int16_t playerY)
{
    return attack_abs_delta16(playerX, actor->x) < 26u &&
           attack_abs_delta16(playerY, actor->y) < 50u;
}

static void set_initial_direction(RastanDcbView *v, int16_t playerX)
{
    /* $9D5E/$A3D6 CMP uses unsigned coordinates. */
    if ((uint16_t)playerX >= (uint16_t)v->x)
    {
        v->xtra1 = 2u;
        v->face = 0x8000u;
    }
    else
    {
        v->xtra1 = (uint16_t)(int16_t)-2;
        v->face = 0x0000u;
    }
}

static void sync_face(RastanDcbView *v)
{
    v->face = ((int16_t)v->xtra1 < 0) ? 0x0000u : 0x8000u;
}

RastanDcbIndex Rastan_GreenWarriorConstruct(
    int16_t spawnX, int16_t incomingY, int16_t playerX)
{
    /* $03:9D3D: incoming Y - $14. */
    RastanDcbIndex dcb =
        Rastan_DcbAlloc(RAST_GREEN_WARRIOR_TYPE,
                        spawnX, (int16_t)(incomingY - 20));
    RastanDcbView v = Rastan_DcbRead(dcb);

    v.shapeSet = 2;
    v.life = RAST_GREEN_WARRIOR_INIT_FIELD_2BB1; /* not HP */
    v.action1 = RAST_GROUND_WARRIOR_GROUND_MOVE;
    v.step1 = 0;
    set_initial_direction(&v, playerX);

    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

RastanDcbIndex Rastan_SwordWarriorConstruct(
    int16_t spawnX, int16_t incomingY, int16_t playerX)
{
    /* $03:A3A9: incoming Y - $18. */
    RastanDcbIndex dcb =
        Rastan_DcbAlloc(RAST_SWORD_WARRIOR_TYPE,
                        spawnX, (int16_t)(incomingY - 24));
    RastanDcbView v = Rastan_DcbRead(dcb);

    v.shapeSet = 2;
    v.life = RAST_SWORD_WARRIOR_INIT_FIELD_2BB1; /* not HP */
    v.timer = 0;
    v.action1 = RAST_GROUND_WARRIOR_GROUND_MOVE;
    v.step1 = 0;
    v.action2 = 0;
    v.step2 = 0;
    set_initial_direction(&v, playerX);

    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

void Rastan_GroundWarriorApplyProbe(
    RastanDcbView *actor,
    RastanGroundProbeResult result,
    uint16_t probeY)
{
    switch (result)
    {
    case RAST_GW_PROBE_REVERSE:
        actor->xtra1 = (uint16_t)(-(int16_t)actor->xtra1);
        sync_face(actor);
        break;
    case RAST_GW_PROBE_ADVANCE:
        actor->x = (int16_t)(actor->x + (int16_t)actor->xtra1);
        break;
    case RAST_GW_PROBE_STEP_UP:
        actor->action1 = RAST_GROUND_WARRIOR_STEP_UP;
        actor->step1 = 0;
        actor->step2 = probeY;
        break;
    case RAST_GW_PROBE_FALL_START:
        actor->action1 = RAST_GROUND_WARRIOR_FALL_START;
        actor->step1 = 0;
        break;
    case RAST_GW_PROBE_LEAP_RISE:
        actor->action1 = RAST_GROUND_WARRIOR_LEAP_RISE;
        actor->step1 = 0;
        break;
    }
}

void Rastan_GroundWarriorAdvanceLeapRise(RastanDcbView *actor)
{
    uint16_t i = actor->step1;
    if (i >= 4u)
    {
        actor->action1 = RAST_GROUND_WARRIOR_LEAP_FALL;
        actor->step1 = 0;
        return;
    }

    actor->y = (int16_t)(actor->y + kLeapRise[i]);
    actor->x = (int16_t)(actor->x + 2 * (int16_t)actor->xtra1);
    actor->step1 = (uint16_t)(i + 1u);
    sync_face(actor);
}

void Rastan_GroundWarriorAdvanceLeapFall(RastanDcbView *actor)
{
    uint16_t i = actor->step1;
    if (i >= 4u)
    {
        actor->action1 = RAST_GROUND_WARRIOR_GROUND_MOVE;
        actor->step1 = 0;
        return;
    }

    actor->y = (int16_t)(actor->y + kLeapFall[i]);
    actor->x = (int16_t)(actor->x + 2 * (int16_t)actor->xtra1);
    actor->step1 = (uint16_t)(i + 1u);
}

void Rastan_GroundWarriorAdvanceFallStart(RastanDcbView *actor)
{
    uint16_t i = actor->step1;
    if (i >= 4u)
    {
        actor->action1 = RAST_GROUND_WARRIOR_FALL_CONTINUE;
        actor->step1 = 0;
        return;
    }

    actor->y = (int16_t)(actor->y + kLeapFall[i]);
    actor->x = (int16_t)(actor->x + (int16_t)actor->xtra1);
    actor->step1 = (uint16_t)(i + 1u);
}

void Rastan_GroundWarriorApplyFallGround(
    RastanDcbView *actor,
    bool groundCarrySet,
    int16_t rawDp0E,
    int16_t landingYOffset)
{
    if (!groundCarrySet)
    {
        actor->y = (int16_t)(actor->y + 6);
        return;
    }

    actor->action1 = RAST_GROUND_WARRIOR_GROUND_MOVE;
    actor->step1 = 0;
    actor->y = (int16_t)(
        (((uint16_t)(actor->y + rawDp0E + 4)) & 0xFFE0u)
        - landingYOffset);
}

void Rastan_GroundWarriorAdvanceStepUp(RastanDcbView *actor)
{
    uint16_t i = actor->step1;
    actor->step1 = (uint16_t)(i + 1u);

    if (i >= 4u)
    {
        actor->step1 = 0;
        actor->step2 = (uint16_t)(actor->step2 - 1u);
        if (actor->step2 == 0u)
        {
            actor->action1 = RAST_GROUND_WARRIOR_STEP_SETTLE;
            return;
        }
        i = 4u;
    }

    actor->y = (int16_t)(actor->y + kStepUp[i]);
    sync_face(actor);
}

void Rastan_GroundWarriorAdvanceStepSettle(RastanDcbView *actor)
{
    uint16_t i = actor->step1;
    actor->step1 = (uint16_t)(i + 1u);

    if (i >= 4u)
    {
        actor->action1 = RAST_GROUND_WARRIOR_GROUND_MOVE;
        actor->step1 = 0;
        return;
    }

    actor->x = (int16_t)(actor->x + (int16_t)actor->xtra1);
    actor->y = (int16_t)(actor->y + kStepSettle[i]);
}

void Rastan_GreenWarriorBeginAttack(RastanDcbView *actor)
{
    actor->action2 = (uint16_t)(actor->action2 + 1u);
    actor->step2 = 0;
    actor->action1 = RAST_GROUND_WARRIOR_COMBAT_OR_DRAW;
}

bool Rastan_GreenWarriorTryBeginAttack(
    RastanDcbView *actor,
    int16_t playerX,
    int16_t playerY)
{
    /* $A080: exact strict 26 x 50 envelope. */
    if (!Rastan_GroundWarriorAttackInRange(actor, playerX, playerY))
        return false;

    Rastan_GreenWarriorBeginAttack(actor);
    return true;
}

bool Rastan_GreenWarriorAdvanceAttack(RastanDcbView *actor)
{
    /*
     * $A005 checks STEP2==9 before its collision-active path.
     * Therefore STEP2 0..8 are the nine active controller updates.
     */
    if (actor->step2 >= 9u)
    {
        actor->step2 = 0;
        actor->action2 = 0;
        actor->action1 = RAST_GROUND_WARRIOR_GROUND_MOVE;
        return true;
    }

    actor->step2 = (uint16_t)(actor->step2 + 1u);
    return false;
}

RastanSwordAttackChoice Rastan_SwordWarriorChooseAttack(
    RastanDcbView *actor,
    int16_t playerX,
    int16_t playerY,
    uint16_t rngWord)
{
    uint16_t slot;

    /* $A69F: exact strict 26 x 50 envelope. */
    if (!Rastan_GroundWarriorAttackInRange(actor, playerX, playerY))
        return RAST_SWORD_CHOICE_NONE;

    slot = (rngWord & 0x0006u) >> 1;

    /*
     * $A6CE table:
     * 0 -> $A6D6 low
     * 1 -> $A712 standing
     * 2 -> $A6F6 jumping
     * 3 -> $A712 standing
     */
    switch (slot)
    {
    case 0: return RAST_SWORD_CHOICE_LOW;
    case 2: return RAST_SWORD_CHOICE_JUMPING;
    case 1:
    case 3:
    default:
        return RAST_SWORD_CHOICE_STANDING;
    }
}

void Rastan_SwordWarriorBeginAttack(
    RastanDcbView *actor,
    RastanSwordAttackChoice choice)
{
    actor->step2 = 0;

    switch (choice)
    {
    case RAST_SWORD_CHOICE_LOW:
        actor->action2 = RAST_SWORD_WARRIOR_ATTACK_LOW;
        actor->action1 = RAST_GROUND_WARRIOR_COMBAT_OR_DRAW;
        actor->y = (int16_t)(actor->y + 19);
        break;

    case RAST_SWORD_CHOICE_JUMPING:
        actor->action2 = RAST_SWORD_WARRIOR_ATTACK_JUMPING;
        actor->action1 = RAST_SWORD_WARRIOR_COMBAT_MACHINE;
        break;

    case RAST_SWORD_CHOICE_STANDING:
        actor->action2 = RAST_SWORD_WARRIOR_ATTACK_STANDING;
        actor->action1 = RAST_GROUND_WARRIOR_COMBAT_OR_DRAW;
        break;

    case RAST_SWORD_CHOICE_NONE:
    default:
        break;
    }
}

bool Rastan_SwordWarriorAdvanceAttack(RastanDcbView *actor)
{
    uint16_t frame = actor->step2;

    if (frame >= 9u)
    {
        if (actor->action2 == RAST_SWORD_WARRIOR_ATTACK_LOW)
            actor->y = (int16_t)(actor->y - 19);

        actor->step2 = 0;
        actor->action2 = 0;
        actor->action1 = RAST_GROUND_WARRIOR_GROUND_MOVE;
        return true;
    }

    /*
     * Corrected shipping semantics:
     * Action2 $04 -> $A765 -> applies the nine-step Y arc.
     * Action2 $02 -> $A7A8 -> standing collision path.
     */
    if (actor->action2 == RAST_SWORD_WARRIOR_ATTACK_JUMPING)
        actor->y = (int16_t)(actor->y + kSwordJumpY[frame]);

    actor->step2 = (uint16_t)(frame + 1u);
    return false;
}

RastanResidentHitOutcome Rastan_ResidentOneHitClassify(
    uint16_t collisionReturn)
{
    return ((collisionReturn & 0x00FFu) != 0u)
        ? RAST_RESIDENT_HIT_KILLED
        : RAST_RESIDENT_HIT_NONE;
}

uint16_t Rastan_GreenWarriorKillScoreUnits(void)
{
    return RAST_GREEN_WARRIOR_SCORE_UNITS;
}

uint16_t Rastan_SwordWarriorKillScoreUnits(void)
{
    return RAST_SWORD_WARRIOR_SCORE_UNITS;
}
