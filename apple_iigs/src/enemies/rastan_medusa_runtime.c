/*
 CeimGS - Medusa runtime

 Original Medusa action and animation state updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_medusa_runtime.h"
#include "rastan_resident_range.h"

static const uint16_t kMedusaHandlers[2] = { 0xEC53, 0xEC5C };

static const uint16_t kTravelShapes[16] = {
    0x080C,0x080C,0x080C,0x080C,
    0x080D,0x080D,0x080D,0x080D,
    0x080E,0x080E,0x080E,0x080E,
    0x080D,0x080D,0x080D,0x080D
};

/* $EE7E, indexed by old STEP2 * 2. Completion happens before STEP2==11. */
static const uint16_t kAttackCompositeSelectors[11] = {
    2,4,6,8,10,12,12,12,6,4,2
};

/* $F020; gas STEP1 uses byte offsets 0,2,4,6. */
static const uint16_t kGasShapes[4] = {
    0x0810,0x0811,0x0812,0x0811
};

static void medusa_sync_face_from_vx(RastanDcbView *medusa)
{
    medusa->face = ((int16_t)medusa->xtra1 < 0) ? 0x0000u : 0x8000u;
}

RastanDcbIndex Rastan_MedusaConstruct(
    int16_t spawnX, int16_t incomingY, int16_t playerX)
{
    /* $EC00: TYA / SEC / SBC #$0010 before allocator. */
    RastanDcbIndex dcb = Rastan_DcbAlloc(
        RAST_MEDUSA_TYPE, spawnX, (int16_t)(incomingY - 16));
    RastanDcbView v = Rastan_DcbRead(dcb);

    v.shapeSet = 2;
    v.life = RAST_MEDUSA_LIFE;
    v.timer = 0;
    v.action1 = RAST_MEDUSA_GROUND_MOVE;
    v.step1 = 0;
    v.action2 = 0;
    v.step2 = 0;
    v.xtra2 = 0;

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

uint16_t Rastan_MedusaHandlerAddress(uint16_t action1)
{
    if ((action1 & 1u) != 0u || action1 > RAST_MEDUSA_GROUND_MOVE)
        return 0;
    return kMedusaHandlers[action1 >> 1];
}

RastanMedusaProbeWork Rastan_MedusaBuildProbeWork(
    const RastanDcbView *medusa)
{
    RastanMedusaProbeWork w;
    const int16_t vx = (int16_t)medusa->xtra1;

    /* Exact $EE94 helper. */
    w.anchorX = (int16_t)(medusa->x + ((vx < 0) ? -8 : 8));
    w.anchorY = medusa->y;
    w.face = medusa->face;
    w.raw50 = -15;
    w.raw52 = 16;
    w.raw54 = -2;
    w.raw56 = 3;
    return w;
}

void Rastan_MedusaApplyGroundProbe(
    RastanDcbView *medusa, uint16_t rawProbeA)
{
    /* $EC6C DEC A / BEQ: only original A==1 takes the X-advance path. */
    if (rawProbeA == 1u)
    {
        medusa->x = (int16_t)(medusa->x + (int16_t)medusa->xtra1);
        return;
    }

    medusa->xtra1 = (uint16_t)(-(int16_t)medusa->xtra1);
    medusa_sync_face_from_vx(medusa);
}

uint16_t Rastan_MedusaAdvanceTravelFrame(RastanDcbView *medusa)
{
    uint16_t i = medusa->step1;

    medusa->step1 = (uint16_t)(i + 1u);
    if (i == 15u)
        medusa->step1 = 0;

    return kTravelShapes[(i < 16u) ? i : 0u];
}

bool Rastan_MedusaTryBeginAttack(
    RastanDcbView *medusa,
    int16_t playerX, int16_t playerY,
    uint16_t rngWord)
{
    /* $ED79: both strict deltas <100, then (RNG & $000F)==0. */
    if (medusa->action2 != 0u ||
        Rastan_ModularAttackDistance(playerX, medusa->x) >= 100u ||
        Rastan_ModularAttackDistance(playerY, medusa->y) >= 100u ||
        (rngWord & 0x000Fu) != 0u)
        return false;

    if ((uint16_t)playerX >= (uint16_t)medusa->x)
    {
        medusa->xtra1 = 0x0002u;
        medusa->face = 0x8000u;
    }
    else
    {
        medusa->xtra1 = 0xFFFEu;
        medusa->face = 0x0000u;
    }

    /* Shipping performs INC twice: Action2 0 -> 2. */
    medusa->action2 = (uint16_t)(medusa->action2 + 2u);
    medusa->step2 = 0;
    medusa->action1 = RAST_MEDUSA_COMBAT_DRAW;
    return true;
}

RastanMedusaAttackStep Rastan_MedusaAdvanceAttack(
    RastanDcbView *medusa,
    uint16_t completionRngWord)
{
    RastanMedusaAttackStep out;
    uint16_t i = medusa->step2;

    out.compositeSelector = 0;
    out.attackActive = (medusa->action2 != 0u);
    out.spawnGas = false;

    if (!out.attackActive)
        return out;

    /* $ECE9: STEP2==11 completes before another selector is processed. */
    if (i == 11u)
    {
        medusa->step2 = 0;
        medusa->action2 = 0;

        /* RNG high bit controls whether current horizontal direction flips. */
        if (completionRngWord >= 0x8000u)
            medusa->xtra1 = (uint16_t)(-(int16_t)medusa->xtra1);
        medusa_sync_face_from_vx(medusa);

        medusa->action1 = RAST_MEDUSA_GROUND_MOVE;
        out.attackActive = false;
        out.compositeSelector = 0;
        return out;
    }

    if (i == 4u)
        out.spawnGas = true;

    if (i < 11u)
    {
        medusa->step2 = (uint16_t)(i + 1u);
        out.compositeSelector = kAttackCompositeSelectors[i];
    }

    return out;
}

RastanDcbIndex Rastan_MedusaSpawnGas(const RastanDcbView *medusa)
{
    RastanDcbIndex dcb = Rastan_DcbAlloc(RAST_MEDUSA_GAS_TYPE, 0, 0);
    RastanDcbView gas = Rastan_DcbRead(dcb);

    gas.life = RAST_MEDUSA_GAS_RAW_CLASS_FIELD;
    gas.timer = RAST_MEDUSA_GAS_TIMER;

    if ((medusa->face & 0x8000u) != 0u)
    {
        gas.action1 = RAST_MEDUSA_GAS_RIGHT;
        gas.x = (int16_t)(medusa->x + 14);
    }
    else
    {
        /* Allocator-cleared Action1 remains zero on this shipping branch. */
        gas.action1 = RAST_MEDUSA_GAS_LEFT;
        gas.x = (int16_t)(medusa->x - 14);
    }

    gas.y = (int16_t)(medusa->y - 20);
    Rastan_DcbWrite(dcb, &gas);
    return dcb;
}

RastanMedusaHitOutcome Rastan_MedusaApplyBodyHit(
    RastanDcbView *medusa,
    int16_t playerX, int16_t playerY,
    uint16_t collisionReturn)
{
    uint16_t damage;

    if (Rastan_UnsignedCoordinateDistance(playerX, medusa->x) >= 0x0100u ||
        Rastan_UnsignedCoordinateDistance(playerY, medusa->y) >= 0x0140u)
        return RAST_MEDUSA_HIT_OFFSCREEN_CLEANUP;

    damage = collisionReturn & 0x00FFu;
    if (damage == 0u)
        return RAST_MEDUSA_HIT_NONE;

    if (damage >= medusa->life)
    {
        medusa->life = (uint16_t)(medusa->life - damage);
        return RAST_MEDUSA_HIT_KILLED;
    }

    medusa->life = (uint16_t)(medusa->life - damage);
    return RAST_MEDUSA_HIT_SURVIVED;
}

RastanMedusaGasCollisionOutcome Rastan_MedusaGasClassifyCollision(
    uint16_t collisionReturn,
    uint16_t playerWeaponSelector)
{
    /*
     * $EF5B ASL / BCC tests original bit 15, with weapon == 3
     * admitting the impact. $EF68 ASL / BMI tests original bit 13,
     * NOT bit 14: A has already been shifted once.
     * Body contact converts even when the shared damage cooldown rejects
     * the requested damage. The result word, not accepted HP loss, owns it.
     */
    if ((collisionReturn & 0x2000u) != 0u)
        return RAST_MEDUSA_GAS_COLLISION_TO_IMPACT;

    if ((collisionReturn & 0x8000u) != 0u && playerWeaponSelector == 3u)
        return RAST_MEDUSA_GAS_COLLISION_TO_IMPACT;

    return RAST_MEDUSA_GAS_COLLISION_CONTINUE;
}

RastanMedusaGasStep Rastan_MedusaGasAdvance(
    RastanDcbView *gas,
    bool movementHelperNonzero)
{
    RastanMedusaGasStep out;
    uint16_t oldByteOffset;
    uint16_t frame;
    int16_t dx;

    out.shape = 0;
    out.convertToImpact = false;

    /* Shipping uses $3750/X=-3 for Action1 0 and $36F9/X=+3 for Action1 2. */
    dx = (gas->action1 == RAST_MEDUSA_GAS_RIGHT) ? 3 : -3;

    if (!movementHelperNonzero)
    {
        out.convertToImpact = true; /* $EF98 converts current DCB to type $24. */
        return out;
    }

    oldByteOffset = gas->step1;
    frame = (oldByteOffset >> 1) & 3u;
    out.shape = kGasShapes[frame];

    gas->step1 = (uint16_t)(oldByteOffset + 2u);
    if (gas->step1 >= 8u)
        gas->step1 = 0;

    gas->x = (int16_t)(gas->x + dx);
    return out;
}
