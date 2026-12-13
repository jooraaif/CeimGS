/*
 CeimGS - Skeleton combat

 Native Skeleton attack decisions and combat state progression.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbskel_skeleton_combat.h"
#include "rastan_resident_range.h"
#include "rastan_dcbskel_enemies.h"

static const int16_t kSkeletonJumpY[9] = {
    -16, -10, -6, -3, 0, 3, 6, 10, 16
};

/*
 * $FDC4..$FE9B: nine six-word records for FACE clear, then nine mirrored
 * records at +$006C for FACE $8000.
 */
static const RastanSkeletonRawAttackRecord kSkeletonAttackRecords[2][9] = {
    {
        {{  5, 19, -16,  1,  15, -10 }},
        {{  3,  7,   2,  7,   5,   7 }},
        {{-23, -2, -10, -6, -23,  -8 }},
        {{-23, -2, -10, -6, -23,  -8 }},
        {{-23, -2, -10, -6, -23,  -8 }},
        {{  3,  7,   2,  7,   5,   7 }},
        {{  5, 19, -16,  1,  15, -10 }},
        {{  5, 19, -16,  1,  15, -10 }},
        {{  5, 19, -16,  1,  15, -10 }}
    },
    {
        {{-19, -5, -16,  1, -15, -10 }},
        {{ -7, -3,   2,  7,  -5,   7 }},
        {{  2, 23, -10, -6,  23,  -8 }},
        {{  2, 23, -10, -6,  23,  -8 }},
        {{  2, 23, -10, -6,  23,  -8 }},
        {{ -7, -3,   2,  7,  -5,   7 }},
        {{-19, -5, -16,  1, -15, -10 }},
        {{-19, -5, -16,  1, -15, -10 }},
        {{-19, -5, -16,  1, -15, -10 }}
    }
};

static void begin_attack_a(RastanDcbView *skel)
{
    skel->action2 = RAST_SKEL_ATTACK_A;
    skel->step2 = 0;
    skel->action1 = RAST_SKEL_COMBAT_DRAW;
}

static void begin_attack_jump(RastanDcbView *skel)
{
    skel->action2 = RAST_SKEL_ATTACK_JUMP;
    skel->step2 = 0;
    skel->action1 = RAST_SKEL_COMBAT_DRAW_ALIAS;
}

static void begin_attack_low(RastanDcbView *skel)
{
    skel->action2 = RAST_SKEL_ATTACK_LOW;
    skel->step2 = 0;
    skel->action1 = RAST_SKEL_COMBAT_DRAW;
    skel->y = (int16_t)(skel->y + 9);
}

RastanSkeletonChoice Rastan_SkeletonChooseCombat(
    RastanDcbView *skel,
    int16_t playerX,
    int16_t playerY,
    uint16_t rngSelect,
    bool jumpClearanceExact,
    uint16_t rngSink)
{
    uint16_t slot;

    /* $FC66: strict |dx|<26 and |dy|<50 before the random table. */
    if (Rastan_ModularAttackDistance(playerX, skel->x) >= 26u ||
        Rastan_ModularAttackDistance(playerY, skel->y) >= 50u)
        return RAST_SKEL_CHOICE_NONE;

    slot = (rngSelect & 0x000Eu) >> 1;

    switch (slot)
    {
    case 0:
        /*
         * $FCAB: Action1 < 3 selects the sink path; Action1 >= 3
         * falls into the ordinary attack-A setup.
         */
        if (skel->action1 < 3u)
        {
            Rastan_SkeletonEnterSink(skel, rngSink);
            return RAST_SKEL_CHOICE_SINK;
        }
        begin_attack_a(skel);
        return RAST_SKEL_CHOICE_ATTACK_A;

    case 1:
    case 6:
        begin_attack_a(skel);
        return RAST_SKEL_CHOICE_ATTACK_A;

    case 2:
        begin_attack_low(skel);
        return RAST_SKEL_CHOICE_ATTACK_LOW;

    case 3:
    case 5:
        /* $FD41: no state change; ordinary combat render/collision continues. */
        return RAST_SKEL_CHOICE_NONE;

    case 4:
        /*
         * $FCD9: jump setup is used only when the $FF84/$37B1 clearance
         * probe returns exactly -32; otherwise control falls into low attack.
         */
        if (jumpClearanceExact)
        {
            begin_attack_jump(skel);
            return RAST_SKEL_CHOICE_ATTACK_JUMP;
        }
        begin_attack_low(skel);
        return RAST_SKEL_CHOICE_ATTACK_LOW;

    case 7:
        Rastan_SkeletonEnterSink(skel, rngSink);
        return RAST_SKEL_CHOICE_SINK;
    }

    return RAST_SKEL_CHOICE_NONE;
}

uint16_t Rastan_SkeletonAttackMainShape(const RastanDcbView *skel)
{
    switch (skel->action2)
    {
    case RAST_SKEL_ATTACK_A:    return 0x1300u;
    case RAST_SKEL_ATTACK_JUMP: return 0x1304u;
    case RAST_SKEL_ATTACK_LOW:  return 0x1303u;
    default:                    return 0x1300u;
    }
}

const RastanSkeletonRawAttackRecord *Rastan_SkeletonAttackRecord(
    const RastanDcbView *skel)
{
    uint16_t frame = skel->step2;
    uint16_t facingRight = (skel->face & 0x8000u) ? 1u : 0u;

    if (frame >= 9u)
        return 0;
    return &kSkeletonAttackRecords[facingRight][frame];
}

RastanSkeletonAttackUpdate Rastan_SkeletonAdvanceAttack(
    RastanDcbView *skel)
{
    uint16_t frame = skel->step2;

    switch (skel->action2)
    {
    case RAST_SKEL_ATTACK_A:
        /* $FB2B: six collision-active frames, STEP2 0..5. */
        if (frame >= 6u)
        {
            skel->step2 = 0;
            skel->action2 = 0;
            skel->action1 = RAST_SKEL_GROUND_MOVE;
            return RAST_SKEL_ATTACK_RETURN_TO_GROUND;
        }
        return RAST_SKEL_ATTACK_ACTIVE;

    case RAST_SKEL_ATTACK_JUMP:
        /* $FAD6: exact nine-frame vertical arc, STEP2 0..8. */
        if (frame >= 9u)
        {
            skel->step2 = 0;
            skel->action2 = 0;
            skel->action1 = RAST_SKEL_GROUND_MOVE;
            return RAST_SKEL_ATTACK_RETURN_TO_GROUND;
        }
        skel->y = (int16_t)(skel->y + kSkeletonJumpY[frame]);
        return RAST_SKEL_ATTACK_ACTIVE;

    case RAST_SKEL_ATTACK_LOW:
        /* $FBC2: eight frames; the +9 entry offset is undone at completion. */
        if (frame >= 8u)
        {
            skel->y = (int16_t)(skel->y - 9);
            skel->step2 = 0;
            skel->action2 = 0;
            skel->action1 = RAST_SKEL_GROUND_MOVE;
            return RAST_SKEL_ATTACK_RETURN_TO_GROUND;
        }
        return RAST_SKEL_ATTACK_ACTIVE;

    default:
        return RAST_SKEL_ATTACK_NOT_ACTIVE;
    }
}

void Rastan_SkeletonAdvanceAttackFrame(RastanDcbView *skel)
{
    /*
     * $FB85 / $FC23: STEP2 increments only on the continue path after the
     * attack collision result is zero, or after a nonlethal hit path chooses
     * to continue rather than entering $FD1E.
     */
    skel->step2 = (uint16_t)(skel->step2 + 1u);
}

RastanSkeletonHitOutcome Rastan_SkeletonApplyAcceptedDamage(
    RastanDcbView *skel, uint16_t collisionReturn)
{
    uint16_t damage = collisionReturn & 0x00FFu;

    if (damage == 0u)
        return RAST_SKEL_HIT_NONE;

    {
        uint16_t oldLife = skel->life;
        skel->life = (uint16_t)(oldLife - damage);
        if (damage >= oldLife)
            return RAST_SKEL_HIT_KILLED;
    }

    return RAST_SKEL_HIT_SURVIVED;
}

uint16_t Rastan_SkeletonAttackKillScoreUnits(uint16_t action2)
{
    /* $FBB1 = 9 for attack A/jump shared path; $FC56 = 4 for low attack. */
    return (action2 == RAST_SKEL_ATTACK_LOW) ? 4u : 9u;
}

RastanSkeletonHitOutcome Rastan_SkeletonClassifyBodyHit(
    RastanDcbView *skel,
    int16_t playerX,
    int16_t playerY,
    uint16_t collisionReturn,
    bool survivingHitRandomBitSet)
{
    uint16_t oldLife;

    /* $FECF: out-of-range path reaches $FF6A cleanup without reward. */
    if (Rastan_UnsignedCoordinateDistance(playerX, skel->x) >= 0x0100u ||
        Rastan_UnsignedCoordinateDistance(playerY, skel->y) >= 0x0140u)
        return RAST_SKEL_HIT_OFFSCREEN_CLEANUP;

    collisionReturn &= 0x00FFu;
    if (collisionReturn == 0u)
        return RAST_SKEL_HIT_NONE;

    oldLife = skel->life;
    skel->life = (uint16_t)(oldLife - collisionReturn);
    if (collisionReturn >= oldLife)
        return RAST_SKEL_HIT_KILLED;

    /*
     * $FF36..$FF56: only while Action1 < 3, an RNG bit can reverse XTRA1
     * and seed raw XTRA3 ($30D9) to 8.
     */
    if (skel->action1 < 3u && survivingHitRandomBitSet)
    {
        skel->xtra1 = (uint16_t)(-(int16_t)skel->xtra1);
        skel->xtra3 = 8u;
    }

    return RAST_SKEL_HIT_SURVIVED;
}

uint16_t Rastan_SkeletonBodyKillScoreUnits(void)
{
    /* $FF59: generic/body lethal path uses LDA #4 / JSR $3498. */
    return 4u;
}
