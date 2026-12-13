/*
 CeimGS - Medusa dispatch

 Coordinate native Medusa actions and associated services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_medusa_scheduler.h"
#include "rastan_resident_range.h"
#include <string.h>

static uint16_t next_rng(RastanMedusaSchedulerContext *c){
    return (c != 0 && c->rng != 0) ? c->rng(c->rngUser) : 0u;
}

static bool prepare_collision(
    RastanDcbIndex d, const RastanDcbView *a,
    RastanMedusaSchedulerContext *c, RastanCollisionInput *i)
{
    if (c->collisionSharedState != 0)
    {
        if (!Rastan_BuildCollisionInput(c->collisionSharedState, i))
            return false;
    }
    else
    {
        memset(i, 0, sizeof(*i));
        if (c->prepareCollisionInput == 0
           || !c->prepareCollisionInput(d, a, i, c->collisionInputUser))return false;
    }
    i->fireSwordSnapshotState = c->fireSwordSnapshotState;
    return true;
}

static RastanTerrainProbeSetup medusa_probe(const RastanDcbView *m){
    RastanMedusaProbeWork w = Rastan_MedusaBuildProbeWork(m);
    RastanTerrainProbeSetup s;
    s.anchorX = w.anchorX;
    s.anchorY = w.anchorY;
    s.raw50 = w.raw50;
    s.raw52 = w.raw52;
    s.raw54 = w.raw54;
    s.raw56 = w.raw56;
    return s;
}

/* Exact shared helper $A276. */
static void update_ground_direction(
    RastanDcbView *m, RastanMedusaSchedulerContext *c)
{
    int32_t dx = (int32_t)(uint16_t)c->playerX - (uint16_t)m->x;
    if (dx >= -48 && dx < 48)
        m->face = (dx >= 0) ? 0x8000u : 0u;
    else
        m->face = ((int16_t)m->xtra1 < 0) ? 0u : 0x8000u;

    if ((next_rng(c) & 0x003Fu) == 0u)
    {
        if ((uint16_t)c->playerX >= (uint16_t)m->x)
        {
            m->xtra1 = 2u;
            m->face = 0x8000u;
        }
        else
        {
            m->xtra1 = (uint16_t)(int16_t)-2;
            m->face = 0u;
        }
    }
}

static RastanMedusaScheduledResult body_collision(
    RastanDcbIndex d, RastanDcbView *m, RastanMedusaSchedulerContext *c)
{
    RastanCollisionInput in;
    RastanMedusaCollisionOutcome co;

    if (Rastan_UnsignedCoordinateDistance(c->playerX, m->x) >= 0x0100u ||
       Rastan_UnsignedCoordinateDistance(c->playerY, m->y) >= 0x0140u){
        if (c->offscreen != 0)
            c->offscreen(d, c->offscreenUser);
        return RAST_MEDUSA_SCHEDULED_OFFSCREEN;
    }

    if (!prepare_collision(d, m, c, &in))
        return RAST_MEDUSA_SCHEDULED_UPDATED;

    co = Rastan_MedusaEvaluateBodyCollision(m, c->playerX, c->playerY, &in);
    Rastan_CollisionImportTargetWrites(d, m, &co.actions);
    if (c->consumeCollisionResult != 0)
        c->consumeCollisionResult(d, m, co.resultWord, &co.actions, c->collisionResultUser);

    if (co.hit == RAST_MEDUSA_HIT_KILLED)
    {
        /* $3498 reads the live DCB, not the scheduler's entry pose. */
        Rastan_DcbWrite(d, m);
        if (c->killed != 0)
            c->killed(d, RAST_MEDUSA_SCORE_UNITS, c->killedUser);
        return RAST_MEDUSA_SCHEDULED_KILLED;
    }
    if (co.hit == RAST_MEDUSA_HIT_SURVIVED)
    {
        /* $EF14 stores LIFE before the $EF21 hurt wave. */
        Rastan_DcbWrite(d, m);
        if (c->nonlethalHit != 0)
            c->nonlethalHit(d, c->nonlethalUser);
    }
    return RAST_MEDUSA_SCHEDULED_UPDATED;
}

static uint16_t advance_attack_layer(
    RastanDcbIndex d, RastanDcbView *m, RastanShapeId *primary,
    RastanMedusaSchedulerContext *c)
{
    RastanMedusaAttackStep step;
    (void)d;

    if (m->action2 == 0u)
    {
        if (Rastan_ModularAttackDistance(c->playerX, m->x) >= 100u ||
           Rastan_ModularAttackDistance(c->playerY, m->y) >= 100u)
            return 0u;
        if (!Rastan_MedusaTryBeginAttack(
                m, c->playerX, c->playerY, next_rng(c)))
            return 0u;
        /* $EDD0-$EDD6 replaces the earlier travel shape in $F03A
         * before tail-entering attack frame zero. */
        *primary = 0x080Cu;
        step=Rastan_MedusaAdvanceAttack(m,0u); /* same-update frame 0 */
    }else{
        step = Rastan_MedusaAdvanceAttack(
            m, (m->step2 == 11u) ? next_rng(c) : 0u);
    }

    if (step.spawnGas)
    {
        RastanDcbIndex gas = Rastan_MedusaSpawnGas(m);
        if (gas != RASTAN_DCB_INVALID_INDEX && c->spawnedGas != 0)
            c->spawnedGas(gas, c->spawnUser);
    }
    return step.compositeSelector;
}

RastanMedusaScheduledResult Rastan_MedusaScheduledStep(
    RastanDcbIndex d, RastanMedusaSchedulerContext *c)
{
    RastanDcbView m;
    RastanShapeId primary;
    uint16_t selector;
    RastanMedusaScheduledResult cr;

    if (c == 0)
        return RAST_MEDUSA_SCHEDULED_UNSUPPORTED;
    m = Rastan_DcbRead(d);
    if (m.type != RAST_MEDUSA_TYPE)
        return RAST_MEDUSA_SCHEDULED_UNSUPPORTED;

    if (m.action1 == RAST_MEDUSA_GROUND_MOVE)
    {
        RastanTerrainProbeSetup s;
        RastanGroundClassResult g;
        if (c->terrainOps == 0)
            return RAST_MEDUSA_SCHEDULED_UNSUPPORTED;

        s = medusa_probe(&m);
        g = Rastan_ClassifyGroundA2C9((uint16_t)(m.xtra1 ^ 0x8000u), &s, c->terrainOps);
        Rastan_MedusaApplyGroundProbe(&m, g.a);

        cr = body_collision(d, &m, c);
        if (cr != RAST_MEDUSA_SCHEDULED_UPDATED)
        {
            Rastan_DcbWrite(d, &m);
            return cr;
        }

        update_ground_direction(&m, c);
        primary = (RastanShapeId)Rastan_MedusaAdvanceTravelFrame(&m);
    }
    else if (m.action1 == RAST_MEDUSA_COMBAT_DRAW)
    {
        cr = body_collision(d, &m, c);
        if (cr != RAST_MEDUSA_SCHEDULED_UPDATED)
        {
            Rastan_DcbWrite(d, &m);
            return cr;
        }
        primary = 0x080Cu;
    }
    else
        return RAST_MEDUSA_SCHEDULED_UNSUPPORTED;

    selector = advance_attack_layer(d, &m, &primary, c);
    if (c->submitComposite != 0)
        c->submitComposite(d, primary, selector, m.face, m.x, m.y, c->compositeUser);
    Rastan_DcbWrite(d, &m);
    return RAST_MEDUSA_SCHEDULED_UPDATED;
}

static RastanTerrainProbeSetup gas_probe(const RastanDcbView *g){
    RastanTerrainProbeSetup s = {0, 0, 0, 0, 0, 0};
    s.anchorX = g->x;
    s.anchorY = g->y;
    s.raw50 = -1;
    s.raw52 = 1;
    s.raw54 = -1;
    s.raw56 = 1;
    return s;
}

static RastanMedusaGasScheduledResult gas_to_impact(
    RastanDcbIndex d, RastanDcbView *g, RastanMedusaSchedulerContext *c)
{
    RastanImpactFrame f;
    g->type = 0x24u;
    g->step1 = 0u;
    f=Rastan_ImpactAdvance(g); /* $EF98 JMP $B7BF */
    if (f.firstFrameSetup)
    {
        if (c->viewEventServices != 0)
            (void)Rastan_DcbViewEventEmitImpact(d, g, c->viewEventServices);
        /* Pass315: legacy impactFirstFrame is ABI/history only. */
    }
    if (f.draw && c->submitShape != 0)
        c->submitShape(d, f.shape, g->x, g->y, c->shapeUser);
    Rastan_DcbWrite(d, g);
    return RAST_MEDUSA_GAS_IMPACT;
}

RastanMedusaGasScheduledResult Rastan_MedusaGasScheduledStep(
    RastanDcbIndex d, RastanMedusaSchedulerContext *c)
{
    RastanDcbView g, player;
    RastanCollisionInput in;
    RastanMedusaGasCollisionResult co;
    RastanTerrainProbeSetup s;
    RastanMedusaGasStep f;
    uint16_t clear;
    int16_t drawX, drawY;

    if (c == 0)
        return RAST_MEDUSA_GAS_UNSUPPORTED;
    g = Rastan_DcbRead(d);
    if (g.type != RAST_MEDUSA_GAS_TYPE)
        return RAST_MEDUSA_GAS_UNSUPPORTED;

    if (prepare_collision(d, &g, c, &in))
    {
        player = Rastan_DcbRead(0u);
        co = Rastan_MedusaGasEvaluateCollision(&g, player.xtra1, &in);
        Rastan_CollisionImportTargetWrites(d, &g, &co.actions);
        if (c->consumeCollisionResult != 0)
            c->consumeCollisionResult(d, &g, co.resultWord, &co.actions, c->collisionResultUser);
        if (co.disposition == RAST_MEDUSA_GAS_COLLISION_TO_IMPACT)
            return gas_to_impact(d, &g, c);
    }

    if (c->terrainMemory == 0)
        return RAST_MEDUSA_GAS_UNSUPPORTED;
    s = gas_probe(&g);
    if (g.action1 == RAST_MEDUSA_GAS_LEFT)
        clear = Rastan_TerrainPrimitive3750WithX(&s, 0, -3, c->terrainMemory);
    else if (g.action1 == RAST_MEDUSA_GAS_RIGHT)
        clear = Rastan_TerrainPrimitive36F9WithX(&s, 0, +3, c->terrainMemory);
    else
        return RAST_MEDUSA_GAS_UNSUPPORTED;

    drawX = g.x;
    drawY = g.y;
    f = Rastan_MedusaGasAdvance(&g, clear != 0u);
    if (f.convertToImpact)
        return gas_to_impact(d, &g, c);

    if (c->submitShape != 0 && f.shape != 0u)
        c->submitShape(d, f.shape, drawX, drawY, c->shapeUser);
    Rastan_DcbWrite(d, &g);
    return RAST_MEDUSA_GAS_UPDATED;
}
