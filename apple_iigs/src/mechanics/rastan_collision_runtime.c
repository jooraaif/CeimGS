/*
 CeimGS - Collision runtime

 Reconstruct native collision comparisons and results.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_collision_runtime.h"

#include "../projectiles/rastan_fire_sword_snapshot.h"
#include "../player/rastan_player_slot0.h"
#include "../dcb/rastan_dcb_runtime.h"

#include <string.h>

const RastanCollisionSecondaryRecord
g_rastanDisabledSecondaryCollision = {
    INT16_MIN,
    -1, -1, -1, -1, -1
};

static uint16_t add_offset(uint16_t base, int16_t offset)
{
    return (uint16_t)(base + (uint16_t)offset);
}

static bool rects_overlap(
    uint16_t left, uint16_t right, uint16_t top, uint16_t bottom,
    const RastanRect16 *other)
{
    /*
     * Shipping comparison form:
     *   left   < other.right
     *   right >= other.left
     *   top    < other.bottom
     *   bottom >= other.top
     *
     * CMP/BCC/BCS are unsigned 16-bit comparisons.
     */
    return left < other->right
        && right >= other->left
        && top < other->bottom
        && bottom >= other->top;
}

static RastanRect16 body_rect(
    const RastanCollisionBodyRecord *body)
{
    RastanRect16 r;
    r.left   = add_offset(body->originX, body->bodyLeft);
    r.right  = add_offset(body->originX, body->bodyRight);
    r.top    = add_offset(body->originY, body->bodyTop);
    r.bottom = add_offset(body->originY, body->bodyBottom);
    return r;
}

static RastanRect16 secondary_rect(
    const RastanCollisionBodyRecord *body,
    const RastanCollisionSecondaryRecord *secondary)
{
    RastanRect16 r;
    r.left   = add_offset(body->originX, secondary->left);
    r.right  = add_offset(body->originX, secondary->right);
    r.top    = add_offset(body->originY, secondary->top);
    r.bottom = add_offset(body->originY, secondary->bottom);
    return r;
}

RastanRect16 Rastan_PlayerBodyRect(
    uint16_t playerAction1,
    uint16_t playerX,
    uint16_t playerY)
{
    RastanRect16 r;

    /*
     * $02:9AD8 has one alternate body box for Action1 == $06.
     */
    if (playerAction1 == 0x0006u)
    {
        r.left   = add_offset(playerX, -6);
        r.right  = add_offset(playerX,  4);
        r.top    = playerY;
        r.bottom = add_offset(playerY, 23);
    }
    else
    {
        r.left   = add_offset(playerX, -4);
        r.right  = add_offset(playerX,  3);
        r.top    = add_offset(playerY, -14);
        r.bottom = add_offset(playerY, 23);
    }

    return r;
}

static RastanRect16 fire_projectile_rect(
    uint16_t x,
    uint16_t y,
    uint16_t geometryMode)
{
    static const int16_t left[4]   = { 0, -8,  0,   0 };
    static const int16_t right[4]  = { 8,  0,  0,   0 };
    static const int16_t top[4]    = { 0,  0,  0, -14 };
    static const int16_t bottom[4] = { 0,  0, 14,   0 };

    RastanRect16 r;
    uint16_t i = (uint16_t)((geometryMode & 0x0006u) >> 1);

    r.left   = add_offset(x, left[i]);
    r.right  = add_offset(x, right[i]);
    r.top    = add_offset(y, top[i]);
    r.bottom = add_offset(y, bottom[i]);
    return r;
}

RastanRect16 Rastan_FireSwordProjectileRect(
    const RastanFireSwordProjectileCollision *p)
{
    return fire_projectile_rect(p->x, p->y, p->geometryMode);
}

static void mark_live_fire_projectile_hit(RastanDcbIndex dcb)
{
    /* $4176 writes the raw lane at the captured offset, not a
     * type-checked projectile object or a whole stale DCB view. */
    if (dcb != RASTAN_DCB_INVALID_INDEX && dcb < 120u && (dcb & 1u) == 0u)
        (void)Rastan_DcbRawWrite16(0x023151u + dcb,
            RAST_FIRE_PROJECTILE_HIT_STATE);
}


void Rastan_CollisionImportTargetWrites(uint16_t dcb,
    RastanDcbView *target, const RastanCollisionActions *actions)
{
    if (target == 0 || actions == 0)
        return;
    if (actions->setTargetTimer)
    {
        if (!actions->executedInline)
            target->timer = actions->targetTimer;
        else if (actions->targetTimerDcb == dcb)
            target->timer = Rastan_DcbRead(dcb).timer;
    }
    if (actions->fireProjectileConsumed && actions->fireProjectileDcb == dcb)
        target->xtra4 = Rastan_DcbRead(dcb).xtra4;
}

uint16_t Rastan_EvaluateCollision(
    const RastanCollisionBodyRecord *body,
    const RastanCollisionSecondaryRecord *secondary,
    RastanCollisionInput *input,
    RastanCollisionActions *actions)
{
    RastanCollisionActions localActions;
    RastanRect16 player;
    RastanRect16 object;
    uint16_t result = 0;
    RastanDcbIndex targetDcb = RASTAN_DCB_INVALID_INDEX;
    const RastanCollisionServices *services;

    if (actions == 0)
        actions = &localActions;
    memset(actions, 0, sizeof(*actions));

    if (body == 0 || secondary == 0 || input == 0)
        return 0;

    /*
     * $3FC1 early-out:
     *   Action1 $14..$18 inclusive suppresses the whole collision query.
     */
    if (input->playerAction1 >= 0x0014u
        && input->playerAction1 < 0x0019u)
        return 0;

    services = input->liveShared != 0 ? input->liveShared->services : 0;
    actions->executedInline = services != 0;
    player = Rastan_PlayerBodyRect(
        input->playerAction1, input->playerX, input->playerY);
    object = body_rect(body);

    /* Primary body/player overlap. */
    if (rects_overlap(
            object.left, object.right, object.top, object.bottom, &player)) {
        result = RAST_COLLISION_BODY_OVERLAP;

        if (body->channel0EDamage != 0u)
        {
            actions->requestChannel0EDamage = true;
            actions->channel0EDamage = body->channel0EDamage;
            /* $4015 JSR $3857 completes before $406A. */
            if (services != 0)
                services->contactDamage(actions->channel0EDamage, services->user);
        }
    }

    /* $4011/$401A: damaging primary contact skips the secondary path,
     * even if $3857 subsequently rejects damage. Offense still follows. */
    if (!actions->requestChannel0EDamage)
    {
        RastanRect16 attack = secondary_rect(body, secondary);

        if (rects_overlap(
                attack.left, attack.right, attack.top, attack.bottom,
                &player)) {
            actions->requestChannel0CDamage = true;
            actions->channel0CDamage = body->channel0CDamage;
            actions->channel0CImpactX =
                add_offset(body->originX, secondary->impactX);
            actions->channel0CImpactY =
                add_offset(body->originY, secondary->impactY);

            /* $405F includes type-$04 allocation before $4065. */
            if (services != 0)
                services->secondaryDamage(actions->channel0CDamage,
                    actions->channel0CImpactX, actions->channel0CImpactY, services->user);
            result |= RAST_COLLISION_SECONDARY_OVERLAP;
        }
    }

    if (services != 0)
    {
        /* $406B selects the live current DCB after the incoming service.
         * Do not reapply the ACT1 gate or regenerate weapon geometry. */
        const RastanPlayerOffenseState *offense = input->liveShared->offense;
        RastanDcbView target;
        targetDcb = *services->currentTarget;
        target = Rastan_DcbRead(targetDcb);
        input->targetType = target.type;
        input->targetTimer = target.timer;
        input->rodBroadcastType = *input->liveShared->rodBroadcastEnemyType;
        input->meleeRect = (RastanRect16){
            offense->left, offense->right, offense->top, offense->bottom};
        input->meleeDamage = offense->damage;
        input->meleeSparkX = offense->sparkX;
        input->meleeSparkY = offense->sparkY;
    }

    /*
     * Rod same-type broadcast precedes all player-weapon geometry tests.
     * $8064 carries PLAYER_ATTACK_HIT + low-byte 100.
     * The zero guard excludes incomplete/non-object host input; no live
     * collision caller targets player type zero in the audited routes.
     */
    if (input->rodBroadcastType != 0u
        && input->targetType == input->rodBroadcastType) {
        return (uint16_t)(result | RAST_ROD_CHAIN_KILL_RETURN);
    }

    /* Player melee attack against the object's primary body. */
    if (rects_overlap(
            object.left, object.right, object.top, object.bottom,
            &input->meleeRect)) {
        if ((int16_t)input->targetTimer < 0)
        {
            input->targetTimer = RAST_MELEE_REHIT_TIMER;
            actions->setTargetTimer = true;
            actions->targetTimer = RAST_MELEE_REHIT_TIMER;
            /* $40C3 stores the live timer BEFORE the spark allocator. */
            if (services != 0)
            {
                RastanDcbView target = Rastan_DcbRead(targetDcb);
                target.timer = actions->targetTimer;
                Rastan_DcbWrite(targetDcb, &target);
                actions->targetTimerDcb = targetDcb;
            }
            actions->spawnTargetHitSpark = true;
            actions->targetHitSparkX = input->meleeSparkX;
            actions->targetHitSparkY = input->meleeSparkY;
            if (services != 0)
            {
                services->targetHitSpark(actions->targetHitSparkX,
                    actions->targetHitSparkY, services->user);
                /* $40D8 reads damage after allocation. */
                input->meleeDamage = input->liveShared->offense->damage;
            }

            return (uint16_t)(
                result
                | RAST_COLLISION_PLAYER_ATTACK_HIT
                | input->meleeDamage);
        }

        /*
         * Shipping jumps to the common final return here rather than testing
         * Fire Sword projectiles after a melee-rectangle overlap was rejected
         * by the target re-hit timer.
         */
        return result;
    }

    /*
     * Random item-drop type $5C bypasses the Fire Sword projectile list.
     * Melee processing above still applies.
     */
    if (input->targetType == RAST_RANDOM_ITEM_DROP_TYPE)
        return result;

    /*
     * Canonical Pass158 producer. entry[0] is the highest captured DCB offset;
     * retail $3FC1 walks the compact list from $3241 downward, so the consumer
     * observes the typed snapshot from its last compact entry back to entry[0].
     */
    if ((int16_t)input->targetTimer < 0
        && input->fireSwordSnapshotState != 0) {
        const RastanFireSwordSnapshotState *snapshot =
            input->fireSwordSnapshotState;
        size_t i = snapshot->entryCount;

        if (i > RASTAN_FIRE_SNAPSHOT_CAPACITY)
            i = RASTAN_FIRE_SNAPSHOT_CAPACITY;

        while (i != 0u)
        {
            const RastanFireSwordSnapshotEntry *p;
            RastanRect16 projectileRect;

            --i;
            p = &snapshot->entry[i];
            projectileRect = fire_projectile_rect(
                (uint16_t)p->x, (uint16_t)p->y, p->geometryMode);

            if (rects_overlap(
                    object.left, object.right, object.top, object.bottom,
                    &projectileRect)) {
                mark_live_fire_projectile_hit(p->dcb);

                actions->fireProjectileConsumed = true;
                actions->fireProjectileIndex = i;
                actions->fireProjectileDcb = p->dcb;
                actions->spawnTargetHitSpark = true;
                actions->targetHitSparkX = (uint16_t)p->x;
                actions->targetHitSparkY = (uint16_t)p->y;
                if (services != 0)
                    services->targetHitSpark(actions->targetHitSparkX,
                        actions->targetHitSparkY, services->user);

                return (uint16_t)(
                    result | RAST_FIRE_PROJECTILE_RETURN);
            }
        }

        return result;
    }

    /* Historical standalone host-array compatibility path. */
    if ((int16_t)input->targetTimer < 0 && input->fireProjectiles != 0)
    {
        size_t i = input->fireProjectileCount;

        while (i != 0u)
        {
            RastanRect16 projectileRect;
            RastanFireSwordProjectileCollision *p;

            --i;
            p = &input->fireProjectiles[i];
            projectileRect = Rastan_FireSwordProjectileRect(p);

            if (rects_overlap(
                    object.left, object.right, object.top, object.bottom,
                    &projectileRect)) {
                mark_live_fire_projectile_hit((RastanDcbIndex)p->dcb);
                p->xtra4 = RAST_FIRE_PROJECTILE_HIT_STATE;

                actions->fireProjectileConsumed = true;
                actions->fireProjectileIndex = i;
                actions->fireProjectileDcb = p->dcb;
                actions->spawnTargetHitSpark = true;
                actions->targetHitSparkX = p->x;
                actions->targetHitSparkY = p->y;
                if (services != 0)
                    services->targetHitSpark(actions->targetHitSparkX,
                        actions->targetHitSparkY, services->user);

                return (uint16_t)(
                    result | RAST_FIRE_PROJECTILE_RETURN);
            }
        }
    }

    return result;
}
