/*
 CeimGS - Mantis collision interface

 Types and declarations for mantis collision.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_MANY_ARMED_BUG_COLLISION_H
#define RASTAN_MANY_ARMED_BUG_COLLISION_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "../mechanics/rastan_collision_runtime.h"

enum
{
    RAST_BUG_BODY_RECORD_ADDR       = 0xB80F,
    RAST_BUG_PROJECTILE_RECORD_ADDR = 0xB81F,
    RAST_BUG_REWARD_UNITS           = 2
};

extern const RastanCollisionBodyRecord g_rastanBugBodyTemplate;
extern const RastanCollisionBodyRecord g_rastanBugProjectileBodyTemplate;

typedef struct RastanBugCollisionOutcome
{
    uint16_t resultWord;
    RastanCollisionActions actions;
    bool killed;
    uint16_t scoreUnits;
} RastanBugCollisionOutcome;

typedef struct RastanBugProjectileCollisionOutcome
{
    uint16_t resultWord;
    RastanCollisionActions actions;
    bool convertToImpact;
} RastanBugProjectileCollisionOutcome;

RastanBugCollisionOutcome Rastan_ManyArmedBugEvaluateBodyCollision(
    const RastanDcbView *bug,
    RastanCollisionInput *input);

RastanBugProjectileCollisionOutcome Rastan_BugProjectileEvaluateCollision(
    const RastanDcbView *projectile,
    RastanCollisionInput *input);

#endif
