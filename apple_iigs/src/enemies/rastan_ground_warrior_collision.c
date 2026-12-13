/*
 CeimGS - Ground warrior collision

 Native contact and attack geometry for ground warriors.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_ground_warrior_collision.h"

#include <string.h>

const RastanCollisionBodyRecord
g_rastanGreenWarriorBodyTemplate = {
    0, 0,
    -2, +3,
    -15, +20,
    8, 4
};

const RastanCollisionBodyRecord
g_rastanSwordWarriorBodyTemplate = {
    0, 0,
    -2, +3,
    -15, +24,
    8, 0
};

const RastanCollisionSecondaryRecord
g_rastanGroundWarriorAttackHitbox[2][10] = {
    {
        { +9,+14,-22,-11, +9,-16 },
        { +9,+14,-22,-11, +9,-16 },
        { +5, +9, -7, -5, +5, -6 },
        { -3, -2, -6, -3, -3, -4 },
        {-23, -5,-17,-14,-20,-15 },
        {-23, -5,-17,-14,-20,-15 },
        {-23, -5,-17,-14,-20,-15 },
        { -3, -2, -6, -3, -3, -4 },
        { +5, +9, -7, -5, +5, -6 },
        { +9,+14,-22,-11, +9,-16 }
    },
    {
        {-14, -9,-22,-11, -9,-16 },
        {-14, -9,-22,-11, -9,-16 },
        { -9, -5, -7, -5, -5, -6 },
        { +2, +3, -6, -3, +3, -4 },
        { +5,+23,-17,-14,+20,-15 },
        { +5,+23,-17,-14,+20,-15 },
        { +5,+23,-17,-14,+20,-15 },
        { +2, +3, -6, -3, +3, -4 },
        { -9, -5, -7, -5, -5, -6 },

        /*
         * Shipping byte-for-byte final entry differs from the apparent mirror:
         * impact X is -6 here, not -9. Preserve it as authored.
         */
        {-14, -9,-22,-11, -6,-16 }
    }
};

static uint16_t score_for_type(RastanDcbType type)
{
    if (type == 0x02u)
        return RAST_GREEN_WARRIOR_SCORE_UNITS;
    if (type == 0x1Eu)
        return RAST_SWORD_WARRIOR_SCORE_UNITS;
    return 0u;
}

RastanGroundWarriorCollisionOutcome
Rastan_GroundWarriorEvaluateCollision(
    const RastanDcbView *actor,
    bool attackSecondaryActive,
    uint16_t attackFrame,
    RastanCollisionInput *input)
{
    RastanGroundWarriorCollisionOutcome out;
    RastanCollisionBodyRecord body;
    const RastanCollisionSecondaryRecord *secondary;

    memset(&out, 0, sizeof(out));

    if (actor == 0 || input == 0)
        return out;

    if (actor->type == 0x02u)
        body = g_rastanGreenWarriorBodyTemplate;
    else if (actor->type == 0x1Eu)
        body = g_rastanSwordWarriorBodyTemplate;
    else
        return out;

    body.originX = (uint16_t)actor->x;
    body.originY = (uint16_t)actor->y;

    secondary = &g_rastanDisabledSecondaryCollision;

    if (attackSecondaryActive)
    {
        uint16_t bank = ((int16_t)actor->face < 0) ? 1u : 0u;
        uint16_t frame = attackFrame;
        if (frame > 9u)
            frame = 9u;
        secondary = &g_rastanGroundWarriorAttackHitbox[bank][frame];
    }

    input->targetType = actor->type;
    input->targetTimer = actor->timer;

    out.resultWord = Rastan_EvaluateCollision(
        &body, secondary, input, &out.actions);

    /*
     * Shipping accepted-hit path masks `$3FC1` with $00FF and destroys
     * immediately on any non-zero damage. `$2BB1=48` is not HP.
     */
    if ((out.resultWord & 0x00FFu) != 0u)
    {
        out.killed = true;
        out.scoreUnits = score_for_type(actor->type);
    }

    return out;
}
