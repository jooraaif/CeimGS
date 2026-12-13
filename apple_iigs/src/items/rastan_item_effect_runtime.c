/*
 CeimGS - Item effects

 Apply the original collected-item effects to game state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_item_effect_runtime.h"

#include <string.h>

static void clear_plan(RastanItemPickupPlan *out)
{
    out->item = RAST_ITEM_JEWEL_BLUE;
    out->shape = 0u;
    out->nominalScore = 0u;
    out->effect = RAST_ITEM_EFFECT_SCORE_ONLY;
    out->lifeValue = 0;
    out->clampLifeToMax = 0u;
    out->defenseMode = 0u;
    out->defenseUses = 0u;
    out->stateValue = 0u;
    out->effectBeforeScore = 1u;
}

int Rastan_BuildItemPickupPlan(uint16_t action1,
                                    uint32_t currentScore,
                                    RastanItemPickupPlan *out)
{
    const RastanItemDropDef *def;
    uint16_t index;

    if (out == 0)
        return 0;
    clear_plan(out);

    if ((action1 & 1u) != 0u || action1 > 0x003Eu)
        return 0;

    index = (uint16_t)(action1 >> 1);
    def = &g_rastanItemDropTable[index];

    out->item = def->item;
    out->shape = def->shape;
    out->nominalScore = def->score;

    switch (def->item)
    {
    case RAST_ITEM_JEWEL_BLUE:
    case RAST_ITEM_JEWEL_GREEN:
    case RAST_ITEM_JEWEL_RED:
        out->effect = RAST_ITEM_EFFECT_SCORE_ONLY;
        break;

    case RAST_ITEM_GOLDEN_SHEEP:
        out->effect = RAST_ITEM_EFFECT_SET_LIFE;
        out->lifeValue = RAST_ITEM_MAX_LIFE;
        break;

    case RAST_ITEM_SHIELD:
        out->effect = RAST_ITEM_EFFECT_DEFENSE;
        out->defenseMode = RAST_ITEM_DEFENSE_SHIELD;
        out->defenseUses = Rastan_DefenseUsesForScore(currentScore);
        break;

    case RAST_ITEM_MANTLE:
        out->effect = RAST_ITEM_EFFECT_DEFENSE;
        out->defenseMode = RAST_ITEM_DEFENSE_MANTLE;
        out->defenseUses = Rastan_DefenseUsesForScore(currentScore);
        break;

    case RAST_ITEM_ARMOR:
        out->effect = RAST_ITEM_EFFECT_DEFENSE;
        out->defenseMode = RAST_ITEM_DEFENSE_ARMOR;
        out->defenseUses = Rastan_DefenseUsesForScore(currentScore);
        break;

    case RAST_ITEM_MEDICINE_SMALL:
        out->effect = RAST_ITEM_EFFECT_LIFE_DELTA;
        out->lifeValue = 8;
        out->clampLifeToMax = 1u;
        break;

    case RAST_ITEM_MEDICINE_LARGE:
        out->effect = RAST_ITEM_EFFECT_LIFE_DELTA;
        out->lifeValue = 12;
        out->clampLifeToMax = 1u;
        break;

    case RAST_ITEM_POISON_SMALL:
        out->effect = RAST_ITEM_EFFECT_LIFE_DELTA;
        out->lifeValue = -4;
        break;

    case RAST_ITEM_POISON_LARGE:
        out->effect = RAST_ITEM_EFFECT_LIFE_DELTA;
        out->lifeValue = -8;
        break;

    case RAST_ITEM_RING:
        out->effect = RAST_ITEM_EFFECT_RING_STATE;
        out->stateValue = RAST_ITEM_RING_ACTIVE_RAW;
        break;

    case RAST_ITEM_NECKLACE:
        out->effect = RAST_ITEM_EFFECT_NECKLACE_TIMER;
        out->stateValue = Rastan_TimedItemDurationForScore(currentScore);
        break;

    case RAST_ITEM_ROD:
        out->effect = RAST_ITEM_EFFECT_ROD_TIMER;
        out->stateValue = Rastan_TimedItemDurationForScore(currentScore);
        break;
    }

    return 1;
}

static int defense_pickup_allowed(uint16_t incomingMode,
                                  const RastanItemEffectState *state)
{
    if ((int16_t)state->defenseUses < 0)
        return 1;

    if (incomingMode == RAST_ITEM_DEFENSE_ARMOR)
        return 1;

    if (incomingMode == RAST_ITEM_DEFENSE_SHIELD)
    {
        if (state->defenseMode != RAST_ITEM_DEFENSE_ARMOR)
            return 1;
    }
    else
    {
        /* Mantle accepts an ordinary refresh while already in Mantle mode. */
        if (state->defenseMode == RAST_ITEM_DEFENSE_MANTLE)
            return 1;
    }

    /* Exact final escape gate in both $3AC7 and $3AEE. */
    return state->playerAction1 == 0u;
}

int Rastan_ApplyItemPickupPlan(const RastanItemPickupPlan *plan,
                                    RastanItemEffectState *state,
                                    RastanItemEffectActions *actions)
{
    RastanItemEffectActions localActions;
    uint16_t v;

    if (plan == 0 || state == 0)
        return 0;

    memset(&localActions, 0, sizeof(localActions));
    localActions.tail = RAST_ITEM_EFFECT_TAIL_NORMAL;

    switch (plan->effect)
    {
    case RAST_ITEM_EFFECT_SCORE_ONLY:
        break;

    case RAST_ITEM_EFFECT_SET_LIFE:
        state->playerLife = (uint16_t)plan->lifeValue;
        break;

    case RAST_ITEM_EFFECT_DEFENSE:
        if (!defense_pickup_allowed(plan->defenseMode, state))
        {
            if (actions != 0)
                *actions = localActions;
            return 0;
        }
        state->defenseUses = plan->defenseUses;
        state->defenseMode = plan->defenseMode;
        localActions.residentHelperAddress = RAST_ITEM_HELPER_DEFENSE_HUD;
        break;

    case RAST_ITEM_EFFECT_LIFE_DELTA:
        if (plan->lifeValue >= 0)
        {
            v = (uint16_t)(state->playerLife + (uint16_t)plan->lifeValue);
            if (plan->clampLifeToMax != 0u && v >= RAST_ITEM_MAX_LIFE)
                v = RAST_ITEM_MAX_LIFE;
            state->playerLife = v;
        }
        else
        {
            const uint16_t magnitude = (uint16_t)(-(int32_t)plan->lifeValue);
            const uint16_t before = state->playerLife;

            if (before > magnitude)
            {
                state->playerLife = (uint16_t)(before - magnitude);
            }
            else
            {
                state->playerLife = 0u;

                /* Existing hurt/death states skip the transition service. */
                if (state->playerAction1 != 0x0018u
                    && state->playerAction1 != 0x0014u
                    && state->playerAction1 != 0x0016u) {
                    state->playerAction1 = 0x0018u;
                    state->playerStep1 = 0u;
                    localActions.requestPoisonDeathService = 1u;
                }
            }
            localActions.tail = RAST_ITEM_EFFECT_TAIL_POISON;
        }
        break;

    case RAST_ITEM_EFFECT_RING_STATE:
        state->ringState = plan->stateValue;
        localActions.residentHelperAddress = RAST_ITEM_HELPER_RING_HUD;
        break;

    case RAST_ITEM_EFFECT_NECKLACE_TIMER:
        state->necklaceTimer = plan->stateValue;
        localActions.residentHelperAddress = RAST_ITEM_HELPER_NECKLACE_HUD;
        break;

    case RAST_ITEM_EFFECT_ROD_TIMER:
        state->rodTimer = plan->stateValue;
        localActions.residentHelperAddress = RAST_ITEM_HELPER_ROD_HUD;
        break;
    }

    if (actions != 0)
        *actions = localActions;
    return 1;
}
