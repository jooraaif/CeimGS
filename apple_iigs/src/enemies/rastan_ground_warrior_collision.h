/*
 CeimGS - Ground warrior collision interface

 Types and declarations for ground warrior collision.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_GROUND_WARRIOR_COLLISION_H
#define RASTAN_GROUND_WARRIOR_COLLISION_H

#include <stdbool.h>
#include <stdint.h>

#include "../dcb/rastan_dcb_runtime.h"
#include "../mechanics/rastan_collision_runtime.h"
#include "rastan_resident_ground_warriors.h"

enum
{
    RAST_GREEN_WARRIOR_COLLISION_RECORD_ADDR = 0xA393,
    RAST_SWORD_WARRIOR_COLLISION_RECORD_ADDR = 0xA8F1,
    RAST_GROUND_WARRIOR_ATTACK_BOX_TABLE_ADDR = 0xA0E3,
    RAST_GROUND_WARRIOR_ATTACK_BANK_BYTES = 0x0078
};

extern const RastanCollisionBodyRecord
    g_rastanGreenWarriorBodyTemplate;
extern const RastanCollisionBodyRecord
    g_rastanSwordWarriorBodyTemplate;

/*
 * Shipping table at $A0E3:
 *   [raw FACE nonnegative bank][10 frames]
 *   [raw FACE negative bank][10 frames]
 */
extern const RastanCollisionSecondaryRecord
    g_rastanGroundWarriorAttackHitbox[2][10];

typedef struct RastanGroundWarriorCollisionOutcome
{
    uint16_t resultWord;
    bool killed;
    uint16_t scoreUnits;
    RastanCollisionActions actions;
} RastanGroundWarriorCollisionOutcome;

/*
 * Evaluate one shipping `$02` or `$1E` collision submission.
 *
 * `attackSecondaryActive=false` selects the disabled `$8212` descriptor.
 * `attackFrame` is the old STEP2 value used by shipping when the attack
 * secondary box is active.
 */
RastanGroundWarriorCollisionOutcome
Rastan_GroundWarriorEvaluateCollision(
    const RastanDcbView *actor,
    bool attackSecondaryActive,
    uint16_t attackFrame,
    RastanCollisionInput *input);

#endif
