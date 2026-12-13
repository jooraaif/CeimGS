/*
 CeimGS - Item effects interface

 Types and declarations for item effects.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_ITEM_EFFECT_RUNTIME_H
#define RASTAN_ITEM_EFFECT_RUNTIME_H

#include <stdint.h>
#include "rastan_items.h"

typedef enum RastanItemEffectKind
{
    RAST_ITEM_EFFECT_SCORE_ONLY = 0,
    RAST_ITEM_EFFECT_SET_LIFE,
    RAST_ITEM_EFFECT_DEFENSE,
    RAST_ITEM_EFFECT_LIFE_DELTA,
    RAST_ITEM_EFFECT_RING_STATE,
    RAST_ITEM_EFFECT_NECKLACE_TIMER,
    RAST_ITEM_EFFECT_ROD_TIMER
} RastanItemEffectKind;

enum
{
    RAST_ITEM_MAX_LIFE = 0x0030,
    RAST_ITEM_RING_ACTIVE_RAW = 0x0000,
    RAST_ITEM_DEFENSE_SHIELD = 0,
    RAST_ITEM_DEFENSE_MANTLE = 1,
    RAST_ITEM_DEFENSE_ARMOR = 2,

    /* Resident item-effect helper entry points called before score award. */
    RAST_ITEM_HELPER_DEFENSE_HUD  = 0x4423,
    RAST_ITEM_HELPER_RING_HUD     = 0x4356,
    RAST_ITEM_HELPER_NECKLACE_HUD = 0x4398,
    RAST_ITEM_HELPER_ROD_HUD      = 0x43E1
};

typedef struct RastanItemPickupPlan
{
    RastanItemKind item;
    uint16_t shape;
    uint16_t nominalScore;
    RastanItemEffectKind effect;

    /* Used by SET_LIFE or LIFE_DELTA. LIFE_DELTA is signed. */
    int16_t lifeValue;
    uint16_t clampLifeToMax;

    /* DEFENSE: exact mode $45E5 and use count $45E3. */
    uint16_t defenseMode;
    uint16_t defenseUses;

    /* RING_STATE / NECKLACE_TIMER / ROD_TIMER raw installed value. */
    uint16_t stateValue;

    /* Shipping $3A13 installs item state before jumping to score award $3A76. */
    uint16_t effectBeforeScore;
} RastanItemPickupPlan;

/*
 * Raw mutable state touched by the item jump-table handlers at $3AA9..$3BBF.
 * The field names intentionally retain the proven global/player roles only;
 * no additional higher-level semantics are inferred.
 */
typedef struct RastanItemEffectState
{
    uint16_t playerAction1;      /* player slot $2C29 */
    uint16_t playerStep1;        /* player slot $2D19 */
    uint16_t playerLife;         /* player slot $2BB1 */

    uint16_t defenseUses;        /* $45E3, negative means inactive */
    uint16_t defenseMode;        /* $45E5 */
    uint16_t ringState;          /* $45E7 */
    uint16_t necklaceTimer;      /* $45E9 */
    uint16_t rodTimer;           /* $45EB */
} RastanItemEffectState;

typedef enum RastanItemEffectTail
{
    RAST_ITEM_EFFECT_TAIL_NONE = 0,
    RAST_ITEM_EFFECT_TAIL_NORMAL,
    RAST_ITEM_EFFECT_TAIL_POISON
} RastanItemEffectTail;

typedef struct RastanItemEffectActions
{
    /* One of $4423/$4356/$4398/$43E1, or zero. */
    uint16_t residentHelperAddress;

    /* Poison lethal transition calls JSL $03:0087 before score award. */
    uint16_t requestPoisonDeathService;

    /* Selects the normal $3A76 or poison $3A94 award/feedback tail. */
    RastanItemEffectTail tail;
} RastanItemEffectActions;

/*
 * Build the item-specific effect plan for type $5C.
 * action1 is the shipping even table offset 0..$3E.
 * Returns 1 for a valid table entry, 0 for odd/out-of-range values.
 */
int Rastan_BuildItemPickupPlan(uint16_t action1,
                                    uint32_t currentScore,
                                    RastanItemPickupPlan *out);

/*
 * Exact state mutation/gating performed by the selected $3C00 jump-table
 * handler before the common score/feedback/free tail.
 *
 * Returns 1 when collection is accepted and state is mutated, 0 when the
 * shipping Shield/Mantle gate rejects the pickup and leaves it live.
 */
int Rastan_ApplyItemPickupPlan(const RastanItemPickupPlan *plan,
                                    RastanItemEffectState *state,
                                    RastanItemEffectActions *actions);

#endif
