/*
 CeimGS - Mantis runtime

 Resident movement, attack and animation state updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_many_armed_bug_runtime.h"
#include "rastan_resident_range.h"

static const int16_t kRise[4] = {-4,-3,-2,-1};
static const int16_t kFall[4] = {1,2,3,4};
static const int16_t kStepUp[5] = {-6,-6,-6,-6,-8};
static const int16_t kSettle[4] = {-4,-2,-1,-1};

static const uint16_t kLeftShapes[8] = {
    0x0325,0x0324,0x0323,0x0322,0x0321,0x0320,0x031F,0x0326
};
static const uint16_t kRightShapes[8] = {
    0x0321,0x0322,0x0323,0x0324,0x0325,0x0326,0x031F,0x0320
};

static void sync_face(RastanDcbView *v)
{
    v->face = ((int16_t)v->xtra1 < 0) ? 0x0000u : 0x8000u;
}

RastanDcbIndex Rastan_ManyArmedBugConstruct(
    int16_t spawnX,
    int16_t spawnY,
    int16_t playerX)
{
    /* The encounter table calls $B059, not the inner $B05F entry.
     * TYA / SEC / SBC #$0014 / TAY moves the origin above the FLG row. */
    int16_t originY = (int16_t)((uint16_t)spawnY - 0x0014u);
    RastanDcbIndex dcb = Rastan_DcbAlloc(0x20u, spawnX, originY);
    RastanDcbView v = Rastan_DcbRead(dcb);

    v.shapeSet = 2;
    v.life=48; /* shipping $2BB1 class state, not HP */
    v.action1 = 0x02;
    v.step1 = 0;

    if ((uint16_t)playerX >= (uint16_t)v.x)
    {
        v.xtra1 = 2;
        v.face = 0x8000u;
    }
    else
    {
        v.xtra1 = (uint16_t)(int16_t)-2;
        v.face = 0;
    }

    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

void Rastan_ManyArmedBugApplyGroundProbe(
    RastanDcbView *bug,
    uint16_t probeResult,
    uint16_t probeY)
{
    switch (probeResult)
    {
    case 0:
        bug->xtra1 = (uint16_t)(-(int16_t)bug->xtra1);
        sync_face(bug);
        break;
    case 1:
        bug->x = (int16_t)(bug->x + (int16_t)bug->xtra1);
        break;
    case 2:
        bug->action1 = 0x0C;
        bug->step1 = 0;
        bug->step2 = probeY;
        break;
    case 3:
        bug->action1 = 0x08;
        bug->step1 = 0;
        break;
    default:
        bug->action1 = 0x04;
        bug->step1 = 0;
        break;
    }
}

void Rastan_ManyArmedBugAdvanceLeapRise(RastanDcbView *bug)
{
    uint16_t i = bug->step1;
    if (i >= 4u)
    {
        bug->action1 = 0x06;
        bug->step1 = 0;
        return;
    }
    bug->y = (int16_t)(bug->y + kRise[i]);
    bug->x = (int16_t)(bug->x + 2*(int16_t)bug->xtra1);
    bug->step1 = (uint16_t)(i + 1u);
    sync_face(bug);
}

void Rastan_ManyArmedBugAdvanceLeapFall(RastanDcbView *bug)
{
    uint16_t i = bug->step1;
    if (i >= 4u)
    {
        bug->action1 = 0x02;
        bug->step1 = 0;
        return;
    }
    bug->y = (int16_t)(bug->y + kFall[i]);
    bug->x = (int16_t)(bug->x + 2*(int16_t)bug->xtra1);
    bug->step1 = (uint16_t)(i + 1u);
}

void Rastan_ManyArmedBugAdvanceFallStart(RastanDcbView *bug)
{
    uint16_t i = bug->step1;
    if (i >= 4u)
    {
        bug->action1 = 0x0A;
        bug->step1 = 0;
        return;
    }
    bug->y = (int16_t)(bug->y + kFall[i]);
    bug->x = (int16_t)(bug->x + (int16_t)bug->xtra1);
    bug->step1 = (uint16_t)(i + 1u);
}

void Rastan_ManyArmedBugApplyFallGround(
    RastanDcbView *bug,
    bool groundCarrySet,
    int16_t rawDp0E)
{
    if (!groundCarrySet)
    {
        bug->y = (int16_t)(bug->y + 6);
        return;
    }

    bug->action1 = 0x02;
    bug->step1 = 0;
    /* $B26B: CLC / SBC #$0014 subtracts 21 in 65816 arithmetic. */
    bug->y = (int16_t)((((uint16_t)(bug->y + rawDp0E + 4)) & 0xFFE0u)-21u);
}

void Rastan_ManyArmedBugAdvanceStepUp(RastanDcbView *bug)
{
    uint16_t i = bug->step1;
    bug->step1 = (uint16_t)(i + 1u);
    if (i >= 4u)
    {
        bug->step1 = 0;
        bug->step2 = (uint16_t)(bug->step2 - 1u);
        if (bug->step2 == 0u)
        {
            bug->action1 = 0x0E;
            return;
        }
        i = 4u;
    }
    bug->y = (int16_t)(bug->y + kStepUp[i]);
    sync_face(bug);
}

void Rastan_ManyArmedBugAdvanceStepSettle(RastanDcbView *bug)
{
    uint16_t i = bug->step1;
    bug->step1 = (uint16_t)(i + 1u);
    if (i >= 4u)
    {
        bug->action1 = 0x02;
        bug->step1 = 0;
        return;
    }
    bug->x = (int16_t)(bug->x + (int16_t)bug->xtra1);
    bug->y = (int16_t)(bug->y + kSettle[i]);
}

bool Rastan_ManyArmedBugTryBeginAttack(
    RastanDcbView *bug,
    int16_t playerX,
    int16_t playerY,
    uint16_t rngWord)
{
    /*
     * $B400 is reached only for Action2 0 or 4.
     * Exact gate: |dx|<100, |dy|<100, (RNG & $0F)==0.
     */
    if (bug->action2 != 0u && bug->action2 != 4u)
        return false;

    if (Rastan_ModularAttackDistance(playerX, bug->x) >= 100u ||
       Rastan_ModularAttackDistance(playerY, bug->y) >= 100u ||
       (rngWord & 0x000Fu) != 0u)
        return false;

    Rastan_ManyArmedBugBeginAttack(bug, playerX);
    return true;
}

void Rastan_ManyArmedBugBeginAttack(RastanDcbView *bug, int16_t playerX)
{
    if ((uint16_t)playerX >= (uint16_t)bug->x)
    {
        bug->xtra1 = 2;
        bug->face = 0x8000u;
    }
    else
    {
        bug->xtra1 = (uint16_t)(int16_t)-2;
        bug->face = 0;
    }

    bug->action2=(uint16_t)(bug->action2+2u); /* 0->2 upper, 4->6 lower */
    bug->step2 = 0;
    bug->action1 = 0;
}

RastanBugAttackEvent Rastan_ManyArmedBugAdvanceAttack(
    RastanDcbView *bug,
    uint16_t rngWord)
{
    uint16_t frame = bug->step2;

    /*
     * $B348: steps 3 and 10 invoke $B3BC; step 14 completes.
     */
    if (frame == 14u)
    {
        bug->step2 = 0;
        bug->action2 = (uint16_t)(bug->action2 + 2u);

        /* CMP RNG,#$8000 / BCC skip-negate => 50% direction reversal. */
        if (rngWord >= 0x8000u)
            bug->xtra1 = (uint16_t)(-(int16_t)bug->xtra1);
        sync_face(bug);

        bug->action1 = 0x02;
        /* Released $B380-$B393 advances the multipart pose bank. */
        bug->xtra2 = (uint16_t)(bug->xtra2 + 12u);
        return RAST_BUG_ATTACK_FINISHED;
    }

    bug->step2 = (uint16_t)(frame + 1u);

    if (frame == 3u || frame == 10u)
        return RAST_BUG_ATTACK_SPAWN_PROJECTILE;

    return RAST_BUG_ATTACK_CONTINUE;
}

RastanBugProjectileSpawn Rastan_ManyArmedBugProjectileSpawn(
    const RastanDcbView *bug)
{
    RastanBugProjectileSpawn s;

    if ((bug->face & 0x8000u) != 0u)
    {
        s.x = (int16_t)(bug->x + 14);
        s.action1=0x02; /* right-moving */
    }else{
        s.x = (int16_t)(bug->x - 14);
        s.action1=0x00; /* left-moving */
    }

    /*
     * $B3BC preserves carry from Action2>>3:
     * Action2 2 -> upper origin -16
     * Action2 6 -> lower origin +6
     */
    s.y = (int16_t)(bug->y + ((bug->action2 & 0x0004u) ? 6 : -16));
    s.initField2BB1 = 12;
    return s;
}

RastanDcbIndex Rastan_BugProjectileConstruct(
    const RastanBugProjectileSpawn *spawn)
{
    RastanDcbIndex dcb = Rastan_DcbAlloc(0x22u, spawn->x, spawn->y);
    RastanDcbView v = Rastan_DcbRead(dcb);
    v.life=spawn->initField2BB1; /* not HP */
    v.action1 = spawn->action1;
    v.step1 = 0;
    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

uint16_t Rastan_BugProjectileAdvance(RastanDcbView *projectile)
{
    uint16_t old = projectile->step1;
    uint16_t index = (old >> 1) & 7u;
    uint16_t shape;

    projectile->step1 = (uint16_t)(old + 2u);
    if (projectile->step1 >= 16u)
        projectile->step1 = 0;

    if (projectile->action1 == 0u)
    {
        shape = kLeftShapes[index];
        projectile->x = (int16_t)(projectile->x - 3);
    }
    else
    {
        shape = kRightShapes[index];
        projectile->x = (int16_t)(projectile->x + 3);
    }

    return shape;
}

bool Rastan_ManyArmedBugAcceptedHitKills(uint16_t collisionReturn)
{
    return (collisionReturn & 0x00FFu) != 0u;
}

uint16_t Rastan_ManyArmedBugKillScoreUnits(void)
{
    return 2u;
}

