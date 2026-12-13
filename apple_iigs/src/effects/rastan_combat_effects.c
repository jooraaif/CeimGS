/*
 CeimGS - Combat effects

 Reconstruct combat-related effect creation and state changes.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_combat_effects.h"

const uint16_t g_rastanPlayerHurtSparkShapes[3] =
{
    0x007C, 0x007D, 0x007E
};

const uint16_t g_rastanDestructionExplosionShapes[7] =
{
    0x0075, 0x0076, 0x0077, 0x0078,
    0x0079, 0x007A, 0x007B
};

const uint16_t g_rastanGenericHitSparkShapes[6] =
{
    0x007F, 0x0080, 0x0080, 0x0081, 0x0081, 0x0082
};

/*
 * Resident combat-effect architecture
 * ===================================
 *
 * Type $04 @ $03:394B -- player hurt spark
 * --------------------------------------
 * The player-damage helper near $03:38C8 subtracts damage from Rastan's
 * life and, on the non-terminal hurt path, allocates type $04 at the
 * resolved contact point.
 *
 * Lifecycle:
 *   STEP += 2
 *   0/2/4 -> $007C/$007D/$007E
 *   STEP >= 6 -> free DCB
 *
 * Therefore $04 is specifically feedback for Rastan taking damage.
 *
 *
 * Type $06 @ $03:3CB9 -- shared destruction explosion
 * -----------------------------------------------------
 * Type $06 is primarily entered by rewriting an existing object's DCB type
 * in the common destruction/death path rather than by allocating a fresh
 * independent effect object.
 *
 * The common conversion paths clear the effect step and hand control to
 * $03:3CB9.
 *
 * Lifecycle:
 *   STEP += 2
 *   0..12 -> $0075,$0076,$0077,$0078,$0079,$007A,$007B
 *   STEP >= 14 -> free DCB
 *
 * This is the resident seven-frame death/destruction explosion.
 *
 *
 * Type $08 @ $03:41C6 -- generic successful-hit spark
 * ----------------------------------------------------
 * The resident generic attack-overlap machinery creates type $08 at the
 * resolved hit coordinates when an attack successfully connects.
 *
 * Lifecycle:
 *   STEP += 2
 *   0/2/4/6/8/10 -> $007F,$0080,$0080,$0081,$0081,$0082
 *   STEP >= 12 -> free DCB
 *
 * This is distinct from the player-specific $04 hurt spark and from the
 * longer $06 destruction explosion.
 *
 *
 * Type $24 is the separately reconstructed shared projectile/pest impact
 * burst ($0069,$006A,$006B), used by $10/$22/$28/$5E conversions.
 */

static RastanCombatEffectFrame no_effect_frame(void)
{
    RastanCombatEffectFrame out = { false, 0u, false };
    return out;
}

RastanCombatEffectFrame Rastan_CombatEffectAdvance(
    RastanDcbView *effect)
{
    RastanCombatEffectFrame out = no_effect_frame();
    const uint16_t *table = 0;
    uint16_t frameCount = 0u;
    uint16_t oldStep;
    uint16_t index;

    if (effect == 0)
        return out;

    switch (effect->type)
    {
    case RAST_DCB_PLAYER_HURT_SPARK:
        table = g_rastanPlayerHurtSparkShapes;
        frameCount = 3u;
        break;

    case RAST_DCB_DESTRUCTION_EXPLOSION:
        table = g_rastanDestructionExplosionShapes;
        frameCount = 7u;
        break;

    case RAST_DCB_GENERIC_HIT_SPARK:
        table = g_rastanGenericHitSparkShapes;
        frameCount = 6u;
        break;

    default:
        return out;
    }

    oldStep = effect->step1;

    /* Shipping constructors/conversion paths initialize an even STEP1. */
    if ((oldStep & 1u) != 0u)
        return out;

    index = oldStep >> 1;
    if (index >= frameCount)
    {
        out.freeNow = true;
        return out;
    }

    out.draw = true;
    out.shape = (RastanShapeId)table[index];
    effect->step1 = (uint16_t)(oldStep + 2u);
    return out;
}

