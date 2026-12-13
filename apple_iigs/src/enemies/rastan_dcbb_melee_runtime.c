/*
 CeimGS - Climbing warrior melee runtime

 Native melee state updates and attack progression.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbb_melee_runtime.h"
#include "rastan_resident_range.h"

static const int16_t kJumpY[9] = {
    -16, -10, -6, -3, 0, 3, 6, 10, 16
};

static const uint16_t kStandingShapes[9] = {
    0x0700, 0x0702, 0x0704, 0x0705, 0x0705,
    0x0705, 0x0703, 0x0701, 0x0700
};

static const uint16_t kLowShapes[9] = {
    0x070E, 0x0710, 0x0712, 0x0713, 0x0713,
    0x0713, 0x0711, 0x070F, 0x070E
};

static void begin_standing(RastanDcbView *fighter)
{
    fighter->action2 = RAST_DCBB_FIGHTER_ATTACK_STANDING;
    fighter->step2 = 0;
    fighter->action1 = RAST_DCBB_FIGHTER_COMBAT_DRAW;
}

static void begin_jumping(RastanDcbView *fighter)
{
    fighter->action2 = RAST_DCBB_FIGHTER_ATTACK_JUMPING;
    fighter->step2 = 0;
    fighter->action1 = RAST_DCBB_FIGHTER_COMBAT_DRAW_ALIAS;
}

static void begin_low(RastanDcbView *fighter)
{
    fighter->action2 = RAST_DCBB_FIGHTER_ATTACK_LOW;
    fighter->step2 = 0;
    fighter->action1 = RAST_DCBB_FIGHTER_COMBAT_DRAW;
    fighter->y = (int16_t)(fighter->y + 13);
}

/* $F846..$F879: DEC XTRA3 and test its new sign before either
 * proximity comparison or RNG. Only the idle attack chooser enters here. */
bool Rastan_DcbbAttackReady(RastanDcbView *fighter,
                                 int16_t playerX, int16_t playerY)
{
    fighter->xtra3 = (uint16_t)(fighter->xtra3 - 1u);
    return (fighter->xtra3 & 0x8000u) != 0u &&
        Rastan_ModularAttackDistance(playerX, fighter->x) < 26u &&
        Rastan_ModularAttackDistance(playerY, fighter->y) < 50u;
}

RastanDcbbAttackChoice Rastan_DcbbChooseAttack(
    RastanDcbView *fighter,
    int16_t playerX,
    int16_t playerY,
    uint16_t rngWord,
    bool jumpClearanceExact)
{
    uint16_t slot;

    /* $F846: exact strict proximity gates before RNG dispatch. */
    if (Rastan_ModularAttackDistance(playerX, fighter->x) >= 26u ||
        Rastan_ModularAttackDistance(playerY, fighter->y) >= 50u)
        return RAST_DCBB_ATTACK_NONE;

    slot = (rngWord & 0x0006u) >> 1;

    /*
     * $F883 jump table:
     *   0 -> $F8AB guarded jump
     *   1 -> $F8D7 standing
     *   2 -> $F88B low
     *   3 -> $F8D7 standing
     */
    switch (slot)
    {
    case 0:
        if (jumpClearanceExact)
        {
            begin_jumping(fighter);
            return RAST_DCBB_ATTACK_JUMPING;
        }
        /* $F8B9 BRA $F88B: obstructed jump falls into low attack. */
        begin_low(fighter);
        return RAST_DCBB_ATTACK_LOW;

    case 1:
    case 3:
        begin_standing(fighter);
        return RAST_DCBB_ATTACK_STANDING;

    case 2:
        begin_low(fighter);
        return RAST_DCBB_ATTACK_LOW;
    }

    return RAST_DCBB_ATTACK_NONE;
}

RastanDcbbClearanceWork Rastan_DcbbBuildClearanceWorkFC32(
    const RastanDcbView *fighter)
{
    RastanDcbbClearanceWork w;

    w.anchorY = fighter->y;
    w.anchorX = fighter->x;
    w.face = fighter->face;
    w.raw52 = 25;
    w.raw50 = -14;
    w.raw54 = -2;
    w.raw56 = 3;
    return w;
}

RastanDcbbMeleeWork Rastan_DcbbBuildMeleeWorkFC9E(
    const RastanDcbView *fighter)
{
    RastanDcbbMeleeWork w;

    w.baseX = fighter->x;
    w.baseY = fighter->y;
    w.left = -3;
    w.right = 3;
    w.top = -15;
    w.bottom = 25;
    w.secondaryDamage = Rastan_DcbbMeleeDamage(fighter->xtra2);
    w.contactDamage = 4;
    return w;
}

RastanDcbbAttackStep Rastan_DcbbAdvanceStandingAttack(
    RastanDcbView *fighter)
{
    /*
     * $F634 tests STEP2==8 before the collision-active branch.
     * Therefore STEP2 0..7 are the active collision updates; STEP2==8 is the
     * completion/recovery update, which returns to Action1 $02.
     */
    if (fighter->step2 >= 8u)
    {
        fighter->step2 = 0;
        fighter->action2 = 0;
        fighter->action1 = RAST_DCBB_FIGHTER_GROUND_MOVE;
        return RAST_DCBB_ATTACK_STEP_COMPLETE;
    }

    return RAST_DCBB_ATTACK_STEP_ACTIVE;
}

RastanDcbbAttackStep Rastan_DcbbAdvanceJumpAttack(
    RastanDcbView *fighter)
{
    uint16_t frame = fighter->step2;

    /* $F5D0: STEP2 0..8 form the complete nine-update vertical arc. */
    if (frame >= 9u)
    {
        fighter->step2 = 0;
        fighter->action2 = 0;
        fighter->action1 = RAST_DCBB_FIGHTER_GROUND_MOVE;
        return RAST_DCBB_ATTACK_STEP_COMPLETE;
    }

    fighter->y = (int16_t)(fighter->y + kJumpY[frame]);
    return RAST_DCBB_ATTACK_STEP_ACTIVE;
}

RastanDcbbAttackStep Rastan_DcbbAdvanceLowAttack(
    RastanDcbView *fighter)
{
    /*
     * Entry at $F88B adds +13 Y. $F70A tests STEP2==8 and the completion path
     * restores -13 before returning to ground.
     */
    if (fighter->step2 >= 8u)
    {
        fighter->y = (int16_t)(fighter->y - 13);
        fighter->step2 = 0;
        fighter->action2 = 0;
        fighter->action1 = RAST_DCBB_FIGHTER_GROUND_MOVE;
        return RAST_DCBB_ATTACK_STEP_COMPLETE;
    }

    return RAST_DCBB_ATTACK_STEP_ACTIVE;
}

uint16_t Rastan_DcbbCurrentBodyShape(const RastanDcbView *fighter)
{
    uint16_t frame = fighter->step2;

    switch (fighter->action2)
    {
    case RAST_DCBB_FIGHTER_ATTACK_STANDING:
        if (frame < 9u)
            return kStandingShapes[frame];
        return 0x0700u;

    case RAST_DCBB_FIGHTER_ATTACK_JUMPING:
        /*
         * Jump attack uses the common body/compositor path; the shipping code
         * writes main shape $070B at entry. Weapon attachment remains $FB2B.
         */
        return 0x070Bu;

    case RAST_DCBB_FIGHTER_ATTACK_LOW:
        if (frame < 9u)
            return kLowShapes[frame];
        return 0x070Eu;

    default:
        return 0;
    }
}
