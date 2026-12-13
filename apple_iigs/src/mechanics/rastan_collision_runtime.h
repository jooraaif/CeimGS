/*
 CeimGS - Collision runtime interface

 Types and declarations for collision runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_COLLISION_RUNTIME_H
#define RASTAN_COLLISION_RUNTIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct RastanFireSwordSnapshotState;
struct RastanPlayerOffenseState;
struct RastanDcbView;

/* A single native return word carries independent overlap flags and
 * outgoing damage in the low byte. Callers interpret that word differently:
 * a warrior can die on nonzero damage, while a dropped item requires body
 * overlap. An impact spark alone therefore does not imply a kill/pickup. */
enum
{
    RAST_COLLISION_BODY_OVERLAP        = 0x2000,
    RAST_COLLISION_SECONDARY_OVERLAP   = 0x4000,
    RAST_COLLISION_PLAYER_ATTACK_HIT   = 0x8000,
    RAST_COLLISION_FIRE_PROJECTILE_HIT = 0x0100,

    RAST_COLLISION_DAMAGE_MASK         = 0x00FF,

    RAST_ROD_CHAIN_KILL_RETURN         = 0x8064,
    RAST_FIRE_PROJECTILE_RETURN        = 0x8106,

    RAST_MELEE_REHIT_TIMER             = 3,
    RAST_FIRE_PROJECTILE_HIT_STATE     = 0x0028,

    RAST_RANDOM_ITEM_DROP_TYPE         = 0x005C
};

typedef struct RastanRect16
{
    uint16_t left;
    uint16_t right;
    uint16_t top;
    uint16_t bottom;
} RastanRect16;

/*
 * Exact 16-byte X-side record consumed by shipping $02:3FC1.
 *
 * Words +0/+2 are normally patched with the object's current origin before
 * the call and cleared again afterwards.
 */
typedef struct RastanCollisionBodyRecord
{
    uint16_t originX;             /* +$00 */
    uint16_t originY;             /* +$02 */
    int16_t bodyLeft;             /* +$04 */
    int16_t bodyRight;            /* +$06 */
    int16_t bodyTop;              /* +$08 */
    int16_t bodyBottom;           /* +$0A */
    uint16_t secondaryDamage;     /* legacy storage spelling: +$0C -> $38C8 */
    uint16_t contactDamage;       /* legacy storage spelling: +$0E -> $3857 */
} RastanCollisionBodyRecord;

/*
 * Pass385 canonical binary-safe aliases. The physical member spellings above
 * remain unchanged so the many proven positional initializers keep their exact
 * C ABI and strict-warning behavior.
 */
#define channel0CDamage secondaryDamage
#define channel0EDamage contactDamage

/*
 * Exact 12-byte Y-side descriptor consumed by the secondary player-hit path.
 * +$08/+0A are the impact/spark point relative to the X-record origin.
 */
typedef struct RastanCollisionSecondaryRecord
{
    int16_t left;
    int16_t right;
    int16_t top;
    int16_t bottom;
    int16_t impactX;
    int16_t impactY;
} RastanCollisionSecondaryRecord;

/*
 * Shipping sentinel at $02:8212:
 *   $8000,$FFFF,$FFFF,$FFFF,$FFFF,$FFFF
 *
 * It disables the secondary attack rectangle through ordinary shipping
 * comparisons; the collision evaluator does not special-case it.
 */
extern const RastanCollisionSecondaryRecord
    g_rastanDisabledSecondaryCollision;

typedef struct RastanFireSwordProjectileCollision
{
    uint16_t dcb;
    uint16_t x;
    uint16_t y;

    /*
     * Shipping type-$10 XTRA2 selects one of four even-offset geometry modes:
     * 0,2,4,6.
     */
    uint16_t geometryMode;

    /* Host copy of the projectile field that shipping writes to $0028 on hit. */
    uint16_t xtra4;
} RastanFireSwordProjectileCollision;

/* Production binding for the synchronous resident $3FC1 transaction.
 * currentTarget is the dispatcher-owned even byte offset ($3293). */
typedef struct RastanCollisionServices
{
    const uint16_t *currentTarget;
    void (*contactDamage)(uint16_t damage, void *user);
    void (*secondaryDamage)(uint16_t damage, uint16_t x, uint16_t y, void *user);
    void (*targetHitSpark)(uint16_t x, uint16_t y, void *user);
    void *user;
} RastanCollisionServices;

struct RastanCollisionSharedState;

typedef struct RastanCollisionInput
{
    uint16_t playerAction1;
    uint16_t playerX;
    uint16_t playerY;

    RastanRect16 meleeRect;
    uint16_t meleeDamage;
    uint16_t meleeSparkX;
    uint16_t meleeSparkY;

    uint16_t targetType;
    uint16_t targetTimer;

    /*
     * One-frame Rod broadcast ($45EF). Zero means no useful enemy-type
     * broadcast in normal non-player callers.
     */
    uint16_t rodBroadcastType;

    /*
     * Pass386 canonical producer: the exact Pass158 pre-DODCBS compact snapshot.
     * When non-NULL, $3FC1 consumes this state directly and uses each captured
     * original DCB offset to update the live type-$10 XTRA4 field on hit.
     */
    const struct RastanFireSwordSnapshotState *fireSwordSnapshotState;

    /*
     * Historical standalone host-array facade retained for source compatibility.
     * Typed commercial composition uses fireSwordSnapshotState instead.
     */
    RastanFireSwordProjectileCollision *fireProjectiles;
    size_t fireProjectileCount;

    /* Opt-in live transaction; otherwise retain deferred actions. */
    const struct RastanCollisionSharedState *liveShared;
} RastanCollisionInput;


/* The live owners remain authoritative during the synchronous collision
 * transaction; callbacks can change state before the outgoing hit test. */
typedef struct RastanCollisionSharedState
{
    const struct RastanPlayerOffenseState *offense;
    const uint16_t *rodBroadcastEnemyType;
    const RastanCollisionServices *services;
} RastanCollisionSharedState;

/* Compose only the persistent/live owners proven for resident $3FC1. */
bool Rastan_BuildCollisionInput(
    const RastanCollisionSharedState *shared,
    RastanCollisionInput *input);

typedef struct RastanCollisionActions
{
    bool requestContactDamage;
    uint16_t contactDamage;

    bool requestSecondaryDamage;
    uint16_t secondaryDamage;
    uint16_t secondarySparkX;
    uint16_t secondarySparkY;

    bool setTargetTimer;
    uint16_t targetTimer;

    bool spawnTargetHitSpark;
    uint16_t targetHitSparkX;
    uint16_t targetHitSparkY;

    bool fireProjectileConsumed;
    size_t fireProjectileIndex;
    /* Exact even DCB offset, not the compact list index. */
    uint16_t fireProjectileDcb;
    uint16_t targetTimerDcb; /* valid for inline timer writes */

    /* Diagnostic flags remain populated; do not dispatch these effects twice. */
    bool executedInline;
} RastanCollisionActions;

/* Binary-safe action aliases; legacy storage names remain ABI-compatible. */
#define requestChannel0EDamage requestContactDamage
#define requestChannel0CDamage requestSecondaryDamage
#define channel0CImpactX secondarySparkX
#define channel0CImpactY secondarySparkY

/* Import only the lanes written by $3FC1 into the current controller's
 * local view. A captured projectile offset can now identify a different
 * live object, including this target; do not restore stale XTRA4. */
void Rastan_CollisionImportTargetWrites(uint16_t dcb,
    struct RastanDcbView *target, const RastanCollisionActions *actions);

/* Exact player-body bound builder at shipping $02:9AD8. */
RastanRect16 Rastan_PlayerBodyRect(
    uint16_t playerAction1,
    uint16_t playerX,
    uint16_t playerY);

/* Exact four-mode type-$10 Fire Sword projectile rectangle builder. */
RastanRect16 Rastan_FireSwordProjectileRect(
    const RastanFireSwordProjectileCollision *projectile);

/*
 * Controller-independent reconstruction of resident collision service $3FC1.
 *
 * With a live binding, damage and spark services execute at their original
 * call sites. Actions remain observable; the local scheduler must still
 * import target-local writes. Without a binding, retain deferred actions.
 */
uint16_t Rastan_EvaluateCollision(
    const RastanCollisionBodyRecord *body,
    const RastanCollisionSecondaryRecord *secondary,
    RastanCollisionInput *input,
    RastanCollisionActions *actions);

#endif
