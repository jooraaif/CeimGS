/*
 CeimGS - Weapon pickup dispatch interface

 Types and declarations for weapon pickup dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_WEAPON_PICKUP_SCHEDULER_H
#define RASTAN_WEAPON_PICKUP_SCHEDULER_H

#include <stdint.h>
#include "../audio/rastan_audio_services.h"

#include "../dcb/rastan_dcb_runtime.h"
#include "../mechanics/rastan_collision_runtime.h"
#include "rastan_weapon_pickup_runtime.h"

typedef enum RastanWeaponPickupScheduledResult
{
    RAST_WEAPON_PICKUP_SCHEDULED_UNSUPPORTED = 0,
    RAST_WEAPON_PICKUP_SCHEDULED_UPDATED,
    RAST_WEAPON_PICKUP_SCHEDULED_COLLECTED
} RastanWeaponPickupScheduledResult;

typedef void (*RastanWeaponPickupPrepareCollisionFn)(
    RastanDcbIndex dcb,
    const RastanDcbView *pickup,
    RastanCollisionInput *input,
    void *user);

typedef void (*RastanWeaponPickupConsumeCollisionFn)(
    RastanDcbIndex dcb,
    RastanDcbView *pickup,
    uint16_t resultWord,
    const RastanCollisionActions *actions,
    void *user);

typedef void (*RastanWeaponPickupSubmitShapeFn)(
    RastanDcbIndex dcb,
    uint16_t shape,
    int16_t x,
    int16_t y,
    const RastanDcbView *pickup,
    void *user);

typedef void (*RastanWeaponPickupSetWordFn)(
    uint16_t value,
    void *user);

typedef void (*RastanWeaponPickupRawServiceFn)(
    uint16_t a,
    uint16_t x,
    uint16_t y,
    void *user);

typedef void (*RastanWeaponPickupAwardScoreFn)(
    uint16_t scoreUnits,
    void *user);

typedef void (*RastanWeaponPickupPersistentOrFn)(
    uint16_t index,
    uint16_t mask,
    void *user);

typedef struct RastanWeaponPickupSchedulerContext
{
    uint32_t currentScore; /* score observed by shipping $03:3C40 before award */

    RastanWeaponPickupPrepareCollisionFn prepareCollisionInput;
    void *collisionInputUser;

    RastanWeaponPickupConsumeCollisionFn consumeCollisionResult;
    void *collisionResultUser;

    RastanWeaponPickupSubmitShapeFn submitShape;
    void *shapeUser;

    RastanWeaponPickupSetWordFn setWeaponSelector;
    void *weaponSelectorUser;

    RastanWeaponPickupSetWordFn setSpecialWeaponDuration;
    void *durationUser;

    const RastanAudioServices *audioServices;

    /* Historical ABI only; Pass185 never selects this raw audio callback. */
    /* Raw shipping JSL $03:0087 boundary; arguments are preserved exactly. */
    RastanWeaponPickupRawServiceFn rawService030087;
    void *rawServiceUser;

    RastanWeaponPickupAwardScoreFn awardScore;
    void *scoreUser;

    /* Exact OR into shipping table $45F1,Y for Axe/Mace cleanup. */
    RastanWeaponPickupPersistentOrFn persistentOr45F1;
    void *persistentUser;

    /* Fire-Sword-only packed persistence write to $45F9 after DCB free / DEC $6C. */
    union {
        RastanWeaponPickupSetWordFn setFireSwordPackedState;
        RastanWeaponPickupSetWordFn setFireSwordAuxState; /* compatibility */
    };
    union {
        void *fireSwordPackedStateUser;
        void *fireSwordAuxUser; /* compatibility */
    };
} RastanWeaponPickupSchedulerContext;

RastanCollisionBodyRecord Rastan_WeaponPickupBuildCollisionBody(
    const RastanDcbView *pickup);

/* Native $629A/$634D/$6403: reject bit $0100, then require a nonzero
 * low byte. The shared collision service's projectile effects remain. */
int Rastan_WeaponPickupAcceptsCollision(uint16_t resultWord);

/* Old STEP1 is the byte offset used to fetch the frame before STEP advances. */
int Rastan_WeaponPickupFrameAndAdvance(
    uint16_t dcbType,
    uint16_t oldStep1,
    uint16_t *shapeOut,
    uint16_t *newStep1Out);

RastanWeaponPickupScheduledResult Rastan_WeaponPickupScheduledStep(
    RastanDcbIndex dcb,
    RastanWeaponPickupSchedulerContext *ctx);

#endif
