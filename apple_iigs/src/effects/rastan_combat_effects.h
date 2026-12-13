/*
 CeimGS - Combat effects interface

 Types and declarations for combat effects.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_COMBAT_EFFECTS_H
#define RASTAN_COMBAT_EFFECTS_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"

enum
{
    RAST_DCB_PLAYER_HURT_SPARK = 0x04,
    RAST_DCB_DESTRUCTION_EXPLOSION = 0x06,
    RAST_DCB_GENERIC_HIT_SPARK = 0x08,
    RAST_DCB_IMPACT_BURST = 0x24
};

extern const uint16_t g_rastanPlayerHurtSparkShapes[3];
extern const uint16_t g_rastanDestructionExplosionShapes[7];
extern const uint16_t g_rastanGenericHitSparkShapes[6];


typedef struct RastanCombatEffectFrame
{
    bool draw;
    RastanShapeId shape;
    bool freeNow;
} RastanCombatEffectFrame;

/*
 * Exact controller-local lifecycles for resident handlers:
 *   $04 -> $394B
 *   $06 -> $3CB9
 *   $08 -> $41C6
 *
 * The current (old) STEP1 selects the rendered frame.  STEP1 advances by
 * two only after an active frame is selected.  A terminal STEP1 dispatch
 * frees without drawing.
 */
RastanCombatEffectFrame Rastan_CombatEffectAdvance(
    RastanDcbView *effect);

#endif
