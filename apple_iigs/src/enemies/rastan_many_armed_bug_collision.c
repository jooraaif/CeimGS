/*
 CeimGS - Mantis collision

 Native body and attack collision records.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_many_armed_bug_collision.h"
#include <string.h>

const RastanCollisionBodyRecord g_rastanBugBodyTemplate = {
    0,0,
    -2,+3,
    -15,+20,
    8,4
};

const RastanCollisionBodyRecord g_rastanBugProjectileBodyTemplate = {
    0,0,
    -3,+3,
    -7,+8,
    0,12
};

RastanBugCollisionOutcome Rastan_ManyArmedBugEvaluateBodyCollision(
    const RastanDcbView *bug,
    RastanCollisionInput *input)
{
    RastanBugCollisionOutcome out;
    RastanCollisionBodyRecord body;
    memset(&out, 0, sizeof(out));

    if (bug == 0 || input == 0 || bug->type != 0x20u)
        return out;

    body = g_rastanBugBodyTemplate;
    body.originX = (uint16_t)bug->x;
    body.originY = (uint16_t)bug->y;

    input->targetType = bug->type;
    input->targetTimer = bug->timer;

    out.resultWord = Rastan_EvaluateCollision(
        &body, &g_rastanDisabledSecondaryCollision, input, &out.actions);

    if ((out.resultWord & 0x00FFu) != 0u)
    {
        out.killed = true;
        out.scoreUnits = RAST_BUG_REWARD_UNITS;
    }
    return out;
}

RastanBugProjectileCollisionOutcome Rastan_BugProjectileEvaluateCollision(
    const RastanDcbView *projectile,
    RastanCollisionInput *input)
{
    RastanBugProjectileCollisionOutcome out;
    RastanCollisionBodyRecord body;
    memset(&out, 0, sizeof(out));

    if (projectile == 0 || input == 0 || projectile->type != 0x22u)
        return out;

    body = g_rastanBugProjectileBodyTemplate;
    body.originX = (uint16_t)projectile->x;
    body.originY = (uint16_t)projectile->y;

    input->targetType = projectile->type;
    input->targetTimer = projectile->timer;

    out.resultWord = Rastan_EvaluateCollision(
        &body, &g_rastanDisabledSecondaryCollision, input, &out.actions);

    /* $B6E7 TAX / BNE $B71A: ANY non-zero $3FC1 result converts to $24. */
    out.convertToImpact = (out.resultWord != 0u);
    return out;
}
