/*
 CeimGS - Flying pest dispatch

 Coordinate native small flying enemy updates and collision.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_flying_pest_scheduler.h"

#include <string.h>

const RastanCollisionBodyRecord g_rastanPestBodyTemplate =
    {0, 0, -4, +1, -4, +8, 0, 4};

static uint16_t next_rng(RastanPestSchedulerContext *c)
{
    return (c != 0 && c->rng != 0) ? c->rng(c->rngUser) : 0u;
}

static void maybe_raw_aux(
    RastanDcbIndex d, RastanDcbView *p, RastanPestSchedulerContext *c)
{
    if (p->xtra3 != 0x0008u)
        return;

    if (c->viewEventServices != 0)
        (void)Rastan_DcbViewEventEmitPest8(d, p, c->viewEventServices);

    /*
     * Pass314: Pass148 owns this released view-gated sampled-SFX request.
     * The pre-Pass148 queryAuxGate/rawService pair remains ABI/history only;
     * absence of the typed owner never re-enters a host/raw implementation.
     */
}

static void maybe_variant0_aux(
    RastanDcbIndex d, RastanDcbView *p, RastanPestSchedulerContext *c)
{
    /*
     * `$C4A6`, reached only in the generic `<$18` reseed path after `$C51C`.
     * It can request A=$02DF X=$FFFF Y=$8002.
     */
    if (p->xtra3 != 0u)
        return;

    if (c->viewEventServices != 0)
        (void)Rastan_DcbViewEventEmitPest0(d, p, c->viewEventServices);

    /* Pass314: no legacy/raw fallback when the typed Pass148 owner is absent. */
}

static void reseed(RastanDcbIndex d, RastanDcbView *p, RastanPestSchedulerContext *c)
{
    RastanPestMotion m;
    RastanPestReseedContext rc;
    uint16_t mask = 3u;
    uint16_t vx, vy, phaseRng;
    uint16_t variant = p->xtra3;

    /*
     * `$C4E7` is called independently for X and Y magnitudes.
     * Effective variant `$18` uses the temporary self-modified mask.
     */
    if (variant == 0x18u)
    {
        uint16_t raw = (c->rawDpBA != 0) ? c->rawDpBA(c->rawDpBAUser) : 0u;
        mask = Rastan_PestVariant18Mask(raw);
    }

    vx = Rastan_PestRandomSpeedMagnitudeMasked(next_rng(c), mask);
    vy = Rastan_PestRandomSpeedMagnitudeMasked(next_rng(c), mask);
    phaseRng = next_rng(c);

    m.vx = (int16_t)vx;
    m.vy = (int16_t)vy;
    m.phaseTicks = Rastan_PestRandomPhaseTicks(phaseRng);
    p->action1 = 0x02u;

    /*
     * Valid effective runtime variants are 00/08/10/18. `$18` takes the
     * player-relative policy directly. The generic variants execute `$C51C`,
     * optional `$C4A6`, then consume the policy RNG.
     *
     * Raw constructor selector `$1A` is normalized by shipping before its
     * first render. Keep that normalization mechanical here.
     */
    if (variant > 0x18u)
    {
        p->xtra3 = 0x18u;
        variant = 0x18u;
    }

    if (variant == 0x18u)
    {
        rc.boundX = (int16_t)p->xtra1;
        rc.boundY = (int16_t)p->xtra2;
        rc.playerX = c->playerX;
        rc.playerY = c->playerY;
        Rastan_PestApplyReseedPolicy(
            p, &m, RAST_PEST_RESEED_PLAYER, &rc, 0u);
    }
    else
    {
        RastanPestReseedPolicy policy;
        uint16_t policyRng;

        /* Single resident $C51C owner preserves zero vs stale link. */
        Rastan_PestRefreshLinkedBounds(p, &m);
        p->xtra4 = (uint16_t)m.vx;
        p->xtra5 = (uint16_t)m.vy;

        maybe_variant0_aux(d, p, c);

        policyRng = next_rng(c);
        policy = Rastan_PestChooseReseedPolicy(policyRng);

        rc.boundX = (int16_t)p->xtra1;
        rc.boundY = (int16_t)p->xtra2;
        rc.playerX = c->playerX;
        rc.playerY = c->playerY;

        Rastan_PestApplyReseedPolicy(
            p, &m, policy, &rc,
            (policy == RAST_PEST_RESEED_RANDOM_SIGNS) ? next_rng(c) : 0u);
    }

    p->xtra4 = (uint16_t)m.vx;
    p->xtra5 = (uint16_t)m.vy;
    p->action2 = m.phaseTicks;
}

static void active(RastanDcbView *p)
{
    RastanPestMotion m;
    m.vx = (int16_t)p->xtra4;
    m.vy = (int16_t)p->xtra5;
    m.phaseTicks = p->action2;

    (void)Rastan_PestAdvanceActive(p, &m);

    p->xtra4 = (uint16_t)m.vx;
    p->xtra5 = (uint16_t)m.vy;
    p->action2 = m.phaseTicks;
}

static RastanShapeId advance_shape(RastanDcbView *p)
{
    RastanShapeId shape = Rastan_PestShape(p, p->xtra3);

    /*
     * `$C556..$C56D`: variant $10 increments STEP1 once before the common
     * increment. Others advance once. Wrap occurs when the final value is 8.
     */
    if (p->xtra3 == 0x10u)
        p->step1 = (uint16_t)(p->step1 + 1u);

    p->step1 = (uint16_t)(p->step1 + 1u);
    if (p->step1 == 8u)
        p->step1 = 0u;

    return shape;
}

static RastanPestScheduledResult convert_to_impact(
    RastanDcbIndex d, RastanDcbView *p, RastanPestSchedulerContext *c)
{
    RastanImpactFrame f;

    /* $C4BE-$C58D publish motion and animation before $C5A5 score.
     * The extra-life notice must use this live position, not entry X/Y. */
    Rastan_DcbWrite(d, p);
    if (c->score != 0)
        c->score(d, Rastan_FlyingPestScoreUnits(p->xtra3), c->scoreUser);

    p->type = 0x24u;
    p->step1 = 0u;

    /* `$C5B7 JMP $B7BF`: first impact frame in the same update. */
    f = Rastan_ImpactAdvance(p);
    if (f.firstFrameSetup)
    {
        if (c->viewEventServices != 0)
            (void)Rastan_DcbViewEventEmitImpact(d, p, c->viewEventServices);
        /* Pass315: legacy impactFirstFrame is ABI/history only. */
    }
    if (f.draw && c->submitShape != 0)
        c->submitShape(d, f.shape, p->x, p->y, c->shapeUser);

    Rastan_DcbWrite(d, p);
    return RAST_PEST_SCHEDULED_IMPACT;
}

RastanPestScheduledResult Rastan_PestScheduledStep(
    RastanDcbIndex d, RastanPestSchedulerContext *c)
{
    RastanDcbView p;
    RastanShapeId shape;
    RastanCollisionInput in;
    RastanCollisionBodyRecord body;
    RastanCollisionActions actions;
    uint16_t result = 0u;

    if (c == 0)
        return RAST_PEST_SCHEDULED_UNSUPPORTED;

    p = Rastan_DcbRead(d);
    if (p.type != RAST_FLYING_PEST_TYPE)
        return RAST_PEST_SCHEDULED_UNSUPPORTED;

    maybe_raw_aux(d, &p, c);

    if (p.action1 == 0u)
        reseed(d, &p, c);
    else if (p.action1 == 0x02u)
        active(&p);
    else
        return RAST_PEST_SCHEDULED_UNSUPPORTED;

    /*
     * `$C54B`: animation/draw precedes `$3FC1`.
     */
    shape = advance_shape(&p);
    if (c->submitShape != 0)
        c->submitShape(d, shape, p.x, p.y, c->shapeUser);

    {
        bool haveCollisionInput = false;
        if (c->collisionSharedState != 0)
            haveCollisionInput = Rastan_BuildCollisionInput(
                c->collisionSharedState, &in);
        else if (c->prepareCollisionInput != 0)
        {
            memset(&in, 0, sizeof(in));
            haveCollisionInput = c->prepareCollisionInput(
                d, &p, &in, c->collisionInputUser);
        }

        if (haveCollisionInput)
        {
            body = g_rastanPestBodyTemplate;
            body.originX = (uint16_t)p.x;
            body.originY = (uint16_t)p.y;
            /* Common $3FC1 tests the frame snapshot for pests as for other
             * targets (only type $5C is excluded by that owner). */
            in.fireSwordSnapshotState = c->fireSwordSnapshotState;
            in.targetType = p.type;
            in.targetTimer = p.timer;

            result = Rastan_EvaluateCollision(
                &body, &g_rastanDisabledSecondaryCollision, &in, &actions);

            Rastan_CollisionImportTargetWrites(d, &p, &actions);

            if (c->consumeCollisionResult != 0)
                c->consumeCollisionResult(
                    d, &p, result, &actions, c->collisionResultUser);

            if (Rastan_PestClassifyHit(result) ==
               RAST_PEST_HIT_CONVERT_TO_IMPACT)
                return convert_to_impact(d, &p, c);
        }
    }

    Rastan_DcbWrite(d, &p);
    return RAST_PEST_SCHEDULED_UPDATED;
}

