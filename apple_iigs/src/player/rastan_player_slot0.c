/*
 CeimGS - Player control block

 Bind player state to the reserved native actor slot.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_slot0.h"

#include <stddef.h>
#include <string.h>

#include "rastan_player_action2.h"
#include "rastan_player_attack_geometry.h"
#include "rastan_player_retail_render.h"
#include "rastan_player_weapons.h"

static const uint16_t kSlot0Handlers[17] = {
    0x95B1u,0x95C6u,0x95E4u,0x9602u,0x9668u,0x966Eu,
    0x9668u,0x966Eu,0x9668u,0x9683u,0x972Du,0x97D3u,
    0x96A9u,0x9879u,0x9879u,0x966Eu,0x9668u
};

static const uint16_t kStartWalkShape[7] = {
    0x0006u,0x0007u,0x0007u,0x0008u,0x0008u,0x0007u,0x0007u
};
static const uint16_t kWalkShape[8] = {
    0x0009u,0x0009u,0x000Au,0x000Au,0x000Bu,0x000Bu,0x000Au,0x000Au
};
static const uint16_t kCrouchAttackShape[7] = {
    0x0011u,0x0013u,0x0014u,0x0014u,0x0014u,0x0012u,0x0010u
};
/* $9A74 indexed by the old even STEP2 byte offset.  STEP2=$0C reaches
 * the first word of the following $9A80 table and is therefore nonnegative. */
static const int16_t kCrouchThirdGate[7] = {
    0, -1, -1, -1, -1, 0, 4
};

static RastanPlayerSlot0Result result_with_status(
    RastanPlayerSlot0Status status)
{
    RastanPlayerSlot0Result r;
    memset(&r, 0, sizeof(r));
    r.status = status;
    r.fireSwordDcb = RASTAN_DCB_INVALID_INDEX;
    return r;
}

bool Rastan_PlayerSlot0HandlerForAction(
    uint16_t action1,
    uint16_t *handlerOut)
{
    if ((action1 & 1u) != 0u || action1 > 0x0020u)
        return false;
    if (handlerOut != NULL)
        *handlerOut = kSlot0Handlers[action1 >> 1];
    return true;
}

static int add_signed(uint16_t base, int16_t delta)
{
    return (int)(uint16_t)(base + (uint16_t)delta);
}

static bool submit_draw(
    RastanPlayerSlot0Result *result,
    RastanDrawQueues *queues,
    const RastanPlayerSlot0Context *ctx,
    uint16_t selector,
    uint16_t shape,
    uint16_t x,
    uint16_t y)
{
    RastanDrawSubmitStatus s;
    ++result->drawAttempts;
    s = Rastan_DrawSubmit(
        queues, ctx->groupBase128, shape, x, y,
        ctx->virtualX, ctx->virtualY, ctx->rawScreenOffset2A31,
        selector, NULL);
    if (s == RAST_DRAW_QUEUED)
    {
        ++result->drawQueued;
        return true;
    }
    if (s == RAST_DRAW_CLIPPED)
    {
        ++result->drawClipped;
        return true;
    }
    return false;
}

static bool submit_torso(
    RastanPlayerSlot0Result *result,
    RastanDrawQueues *queues,
    const RastanPlayerSlot0Context *ctx,
    uint16_t selector,
    RastanDcbView *player,
    uint16_t baseX,
    uint16_t baseY,
    bool falling)
{
    RastanPlayerAction2State a2;
    RastanPlayerTorsoPlan plan;
    unsigned i;
    int ok;

    a2.action2 = player->action2;
    a2.step2 = player->step2;
    ok = falling
        ? Rastan_PlayerPlanFallingTorso991B(a2, &plan)
        : Rastan_PlayerPlanTorso99E6(a2, &plan);
    if (!ok)
        return false;

    for (i = 0; i < plan.pieceCount; ++i)
    {
        const uint16_t x = (uint16_t)add_signed(baseX, plan.pieces[i].xOffset);
        const uint16_t y = (uint16_t)add_signed(baseY, plan.pieces[i].yOffset);
        const uint16_t shape = (uint16_t)(plan.pieces[i].shape | player->face);
        if (!submit_draw(result, queues, ctx, selector, shape, x, y))
            return false;
    }

    player->action2 = plan.state.action2;
    player->step2 = plan.state.step2;
    return true;
}

static void apply_offense_plan(
    RastanPlayerOffenseState *offense,
    const RastanPlayerAttackGeometryPlan *plan)
{
    const uint8_t m = plan->writeMask;
    if ((m & RAST_PLAYER_GEOM_WRITE_DAMAGE) != 0u)
        offense->damage = plan->damage;
    if ((m & RAST_PLAYER_GEOM_WRITE_LEFT) != 0u)
        offense->left = plan->left;
    if ((m & RAST_PLAYER_GEOM_WRITE_RIGHT) != 0u)
        offense->right = plan->right;
    if ((m & RAST_PLAYER_GEOM_WRITE_TOP) != 0u)
        offense->top = plan->top;
    if ((m & RAST_PLAYER_GEOM_WRITE_BOTTOM) != 0u)
        offense->bottom = plan->bottom;
    if ((m & RAST_PLAYER_GEOM_WRITE_SPARK_X) != 0u)
        offense->sparkX = plan->sparkX;
    if ((m & RAST_PLAYER_GEOM_WRITE_SPARK_Y) != 0u)
        offense->sparkY = plan->sparkY;
}

static bool weapon_step(
    RastanPlayerSlot0Result *result,
    RastanDrawQueues *queues,
    const RastanPlayerSlot0Context *ctx,
    RastanPlayerOffenseState *offense,
    RastanDcbView *player,
    uint16_t logicalPlayerX,
    uint16_t logicalPlayerY,
    RastanPlayerAttackGeometryPlan *geomOut)
{
    RastanPlayerAttackGeometryPlan g;
    const RastanPlayerWeapon weapon = (RastanPlayerWeapon)player->xtra1;
    const uint8_t faceNegative = (player->face & 0x8000u) != 0u ? 1u : 0u;
    int ok = 0;

    /* $8221 common entry publishes the horizontal disabled sentinel first. */
    offense->left = 0x8000u;
    offense->right = 0x8000u;

    switch (player->action2)
    {
    case RAST_PLAYER_ACTION2_NONE:
        ok = Rastan_PlayerPlanIdleWeaponGeometry(
            weapon, player->action1, player->xtra2, faceNegative,
            logicalPlayerX, logicalPlayerY, &g);
        break;
    case RAST_PLAYER_ACTION2_ATTACK:
        ok = Rastan_PlayerPlanNormalAttackGeometry(
            weapon, player->action1, player->step2, faceNegative,
            logicalPlayerX, logicalPlayerY, &g);
        break;
    case RAST_PLAYER_ACTION2_ATTACK_UP:
        ok = Rastan_PlayerPlanUpAttackGeometry(
            weapon, player->action1, player->step2, faceNegative,
            logicalPlayerX, logicalPlayerY, &g);
        break;
    case RAST_PLAYER_ACTION2_ATTACK_DOWN:
        ok = Rastan_PlayerPlanDownAttackGeometry(
            weapon, player->step2, player->xtra2, faceNegative,
            logicalPlayerX, logicalPlayerY, &g);
        break;
    default:
        return false;
    }
    if (!ok)
        return false;

    apply_offense_plan(offense, &g);
    /* $8221 dispatches to helpers with different write ownership.
     * Idle ($8260/$82C5/$8306) advances only $3061; normal/up
     * ($8374/$8640) read STEP2 but write neither cursor. The torso
     * already advanced STEP2. Only down ($8844) owns both lanes.
     * A zero-initialized plan field is not an instruction to clear DCB. */
    if (player->action2 == RAST_PLAYER_ACTION2_ATTACK_DOWN)
    {
        player->step2 = g.state.step2;
        player->xtra2 = g.state.downSubphase3061;
    }
    else if (player->action2 == RAST_PLAYER_ACTION2_NONE)
    {
        player->xtra2 = g.state.downSubphase3061;
    }

    if (!submit_draw(result, queues, ctx, RAST_DRAW_SELECTOR_0,
                     (uint16_t)(g.shape | player->face), g.drawX, g.drawY))
        return false;

    if (geomOut != NULL)
        *geomOut = g;
    return true;
}

static bool construct_fire_sword(
    RastanPlayerSlot0Result *result,
    const RastanPlayerSlot0Context *ctx,
    const RastanPlayerAttackGeometryPlan *g)
{
    RastanDcbIndex dcb;
    RastanDcbView projectile;

    if (!g->requestFireSwordProjectile)
        return true;

    result->waveServiceRequested = true;
    if (ctx->waveService != NULL)
    {
        result->waveServiceSubmitted = ctx->waveService(
            0u, 0xA02Du, 0xFFFFu, 0x8002u, ctx->waveUser);
    }

    dcb = Rastan_DcbAlloc(0x0010u, (int16_t)g->projectileX, (int16_t)g->projectileY);
    if (dcb == RASTAN_DCB_INVALID_INDEX)
        return false;

    projectile = Rastan_DcbRead(dcb);
    projectile.priority = 0u;
    projectile.step1 = 0u;
    projectile.xtra1 = 0u;
    projectile.xtra2 = g->projectileMode;
    projectile.xtra4 = 0u;
    Rastan_DcbWrite(dcb, &projectile);

    result->fireSwordSpawned = true;
    result->fireSwordDcb = dcb;
    return true;
}

static bool early_common_render(
    RastanPlayerSlot0Result *result,
    RastanDrawQueues *queues,
    const RastanPlayerSlot0Context *ctx,
    uint16_t selector,
    RastanDcbView *p,
    RastanPlayerOffenseState *offense,
    RastanPlayerAttackGeometryPlan *geom)
{
    uint16_t shape;

    switch (p->action1)
    {
    case 0x0000u: /* $95B1 STAND */
        if (!submit_draw(result, queues, ctx, selector,
                         (uint16_t)(0x0006u | p->face),
                         (uint16_t)p->x, (uint16_t)p->y))
            return false;
        if (!submit_torso(result, queues, ctx, selector, p,
                          (uint16_t)p->x, (uint16_t)p->y, false))
            return false;
        return weapon_step(result, queues, ctx, offense, p,
                           (uint16_t)p->x, (uint16_t)p->y, geom);

    case 0x0002u: /* $95C6 START_WALK */
        if ((p->step1 & 1u) != 0u || p->step1 > 12u)
            return false;
        shape = kStartWalkShape[p->step1 >> 1];
        if (!submit_draw(result, queues, ctx, selector,
                         (uint16_t)(shape | p->face),
                         (uint16_t)p->x, (uint16_t)p->y))
            return false;
        p->step1 = (uint16_t)(p->step1 + 2u);
        if (!submit_torso(result, queues, ctx, selector, p,
                          (uint16_t)p->x, (uint16_t)p->y, false))
            return false;
        return weapon_step(result, queues, ctx, offense, p,
                           (uint16_t)p->x, (uint16_t)p->y, geom);

    case 0x0004u: /* $95E4 WALK */
        if ((p->step1 & 1u) != 0u || p->step1 > 14u)
            return false;
        shape = kWalkShape[p->step1 >> 1];
        if (!submit_draw(result, queues, ctx, selector,
                         (uint16_t)(shape | p->face),
                         (uint16_t)p->x, (uint16_t)p->y))
            return false;
        p->step1 = (uint16_t)(p->step1 + 2u);
        if (!submit_torso(result, queues, ctx, selector, p,
                          (uint16_t)p->x, (uint16_t)p->y, false))
            return false;
        return weapon_step(result, queues, ctx, offense, p,
                           (uint16_t)p->x, (uint16_t)p->y, geom);

    case 0x0006u: { /* $9602 CROUCH */
        uint16_t oldStep2 = p->step2;
        uint16_t first = 0x000Fu;
        uint16_t y = (uint16_t)((uint16_t)p->y + 12u);
        if (p->action2 != 0u)
        {
            if (p->action2 == RAST_PLAYER_ACTION2_ATTACK)
            {
                if ((oldStep2 & 1u) != 0u || oldStep2 > 12u)
                    return false;
                first = kCrouchAttackShape[oldStep2 >> 1];
            }
            else
            {
                p->action2 = 0u;
            }
        }
        if (!submit_draw(result, queues, ctx, selector,
                         (uint16_t)(first | p->face),
                         (uint16_t)p->x, y))
            return false;
        if (!submit_draw(result, queues, ctx, selector,
                         (uint16_t)(0x000Du | p->face),
                         (uint16_t)p->x, y))
            return false;
        p->step2 = (uint16_t)(oldStep2 + 2u);
        /* Released $964C BEQ $9655 draws the idle crouch head without
         * consulting the attack-only gate table at $9A74. */
        if (p->action2 == 0u || kCrouchThirdGate[oldStep2 >> 1] >= 0)
        {
            if (!submit_draw(result, queues, ctx, selector,
                             (uint16_t)(0x000Eu | p->face),
                             (uint16_t)p->x, (uint16_t)p->y))
                return false;
        }
        return weapon_step(result, queues, ctx, offense, p,
                           (uint16_t)p->x, (uint16_t)p->y, geom);
    }

    case 0x0008u: /* FALL */
    case 0x000Cu: /* JUMP_DOWN */
    case 0x0010u: /* HIGH_JUMP_DOWN */
    case 0x0020u: /* same $9668 renderer */
        if (!submit_torso(result, queues, ctx, selector, p,
                          (uint16_t)p->x, (uint16_t)p->y, true))
            return false;
        return weapon_step(result, queues, ctx, offense, p,
                           (uint16_t)p->x, (uint16_t)p->y, geom);

    case 0x000Au: /* JUMP_UP */
    case 0x000Eu: /* HIGH_JUMP_UP */
    case 0x001Eu: /* same $966E renderer */
        if (!submit_draw(result, queues, ctx, selector,
                         (uint16_t)(0x000Cu | p->face),
                         (uint16_t)p->x, (uint16_t)p->y))
            return false;
        if (!submit_torso(result, queues, ctx, selector, p,
                          (uint16_t)p->x, (uint16_t)p->y, false))
            return false;
        return weapon_step(result, queues, ctx, offense, p,
                           (uint16_t)p->x, (uint16_t)p->y, geom);

    default:
        return false;
    }
}

static bool retail_only_render(
    RastanPlayerSlot0Result *result,
    RastanDrawQueues *queues,
    const RastanPlayerSlot0Context *ctx,
    uint16_t selector,
    RastanDcbView *p,
    RastanPlayerOffenseState *offense,
    RastanPlayerAttackGeometryPlan *geom)
{
    RastanPlayerRetailRenderInput in;
    RastanPlayerRetailRenderResult plan;
    uint16_t logicalX;
    uint16_t logicalY;
    unsigned i;

    memset(&in, 0, sizeof(in));
    in.action1 = p->action1;
    in.action2 = p->action2;
    in.step1 = p->step1;
    in.step2 = p->step2;
    in.face = p->face;
    in.posX = (uint16_t)p->x;
    in.posY = (uint16_t)p->y;
    plan = Rastan_PlayerRetailRenderPlan(&in);
    if (plan.disposition != RASTAN_PLAYER_RENDER_LOCAL)
        return false;

    for (i = 0; i < plan.drawCount; ++i)
    {
        if (!submit_draw(result, queues, ctx, selector,
                         plan.draws[i].shapeWord,
                         plan.draws[i].x,
                         plan.draws[i].y))
            return false;
    }

    p->step1 = plan.step1;
    p->step2 = plan.step2;
    logicalX = plan.temporarilyAdjustPlayerX ? plan.temporaryPlayerX : (uint16_t)p->x;
    logicalY = plan.temporarilyAdjustPlayerY ? plan.temporaryPlayerY : (uint16_t)p->y;

    if (plan.requestHelper99E6)
    {
        if (!submit_torso(result, queues, ctx, selector, p, logicalX, logicalY, false))
            return false;
    }
    if (plan.requestHelper8221)
    {
        if (!weapon_step(result, queues, ctx, offense, p, logicalX, logicalY, geom))
            return false;
    }
    return true;
}

RastanPlayerSlot0Result Rastan_PlayerSlot0ScheduledStep(
    RastanDcbIndex dcb,
    uint16_t drawQueueSelector,
    RastanPlayerSlot0Context *ctx)
{
    RastanPlayerSlot0Result result = result_with_status(
        RAST_PLAYER_SLOT0_UNSUPPORTED);
    RastanDcbView p;
    RastanDrawQueues queuesWork;
    RastanPlayerOffenseState offenseWork;
    RastanPlayerAttackGeometryPlan geom;
    bool haveGeom = false;
    bool ok;

    if (dcb != 0u)
        return result;
    p = Rastan_DcbRead(dcb);
    if (p.type != 0u || !Rastan_PlayerSlot0HandlerForAction(p.action1, NULL))
        return result;

    if (ctx == NULL || ctx->queues == NULL || ctx->groupBase128 == NULL ||
        ctx->offense == NULL || !Rastan_DrawSelectorIsLive(drawQueueSelector))
        return result_with_status(RAST_PLAYER_SLOT0_BAD_CONTEXT);
    if (p.xtra1 > (uint16_t)RAST_PLAYER_WEAPON_FIRE_SWORD)
        return result_with_status(RAST_PLAYER_SLOT0_BAD_CONTEXT);

    queuesWork = *ctx->queues;
    offenseWork = *ctx->offense;
    memset(&geom, 0, sizeof(geom));

    switch (p.action1)
    {
    case 0x0012u:
    case 0x0014u:
    case 0x0016u:
    case 0x0018u:
    case 0x001Au:
    case 0x001Cu:
        ok = retail_only_render(&result, &queuesWork, ctx, drawQueueSelector,
                                &p, &offenseWork, &geom);
        /* Only renderers that reach $8221 can request a projectile. */
        haveGeom = ok && geom.requestFireSwordProjectile != 0u;
        break;
    default:
        ok = early_common_render(&result, &queuesWork, ctx, drawQueueSelector,
                                 &p, &offenseWork, &geom);
        haveGeom = ok && geom.requestFireSwordProjectile != 0u;
        break;
    }

    if (!ok)
    {
        result.status = RAST_PLAYER_SLOT0_DRAW_ERROR;
        return result;
    }

    if (haveGeom && !construct_fire_sword(&result, ctx, &geom))
    {
        result.status = RAST_PLAYER_SLOT0_ALLOC_ERROR;
        return result;
    }

    *ctx->queues = queuesWork;
    *ctx->offense = offenseWork;
    Rastan_DcbWrite(dcb, &p);
    result.status = RAST_PLAYER_SLOT0_EXECUTED;
    return result;
}

