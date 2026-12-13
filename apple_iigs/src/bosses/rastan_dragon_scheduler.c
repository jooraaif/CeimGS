/*
 CeimGS - Dragon boss dispatch

 Coordinate native Dragon action and animation updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dragon_scheduler.h"
#include "../enemies/rastan_resident_range.h"

#include <string.h>

static const int16_t kEe48YDelta[6] = {1,-1,-1,-1,1,1};
static const uint8_t kEe48CycleSelector[6] = {0,2,4,6,8,10};
static const uint8_t kEe48NegativeSelector[12] = {2,4,6,8,8,8,6,6,4,4,2,2};
static const uint8_t kEecfStartCursor[5] = {2,3,4,1,0};
static const uint8_t kEecfSelectorStream[12] = {12,0,4,8,4,0,12,16,12,0,4,8};

static RastanDragonScheduledResult result0(RastanDragonScheduledStatus s)
{
    RastanDragonScheduledResult r;
    memset(&r, 0, sizeof(r));
    r.status = s;
    r.spawnedFireDcb = RASTAN_DCB_INVALID_INDEX;
    r.spawnedDeathDcb = RASTAN_DCB_INVALID_INDEX;
    return r;
}

static void trace_addr(RastanDragonSchedulerContext *c, uint16_t a)
{
    if (c->trace)
        c->trace(a, c->traceUser);
}

static uint16_t next_rng(RastanDragonSchedulerContext *c)
{
    return c->rngNext(c->rngUser);
}

static uint16_t aim_from_player(
    RastanDragonPrivate *d, const RastanDcbView *p)
{
    uint16_t selector = Rastan_DragonAimFromPlayer(d, p->x, p->y);
    d->renderSelector = selector;
    return selector;
}

static void helper_ee22(RastanDragonSchedulerContext *c)
{
    RastanDragonPrivate *d = c->dragon;
    trace_addr(c, 0xEE22u);
    d->raw20 = (int16_t)(d->raw20 - 1);
    if (d->raw20 < 0)
    {
        d->raw20 = (int16_t)((next_rng(c) & 0x001Fu)+4u);
        d->raw1E ^= 2u;
    }
    d->raw0E = (uint16_t)(d->raw1E + 2u);
}

static void helper_ee48(RastanDragonSchedulerContext *c)
{
    RastanDragonPrivate *d = c->dragon;
    bool cycle = false;
    bool skipY = false;
    trace_addr(c, 0xEE48u);

    if (d->action1 == RAST_DRAGON_TRACK_IDLE)
    {
        cycle = false;
    }
    else if (d->action1 >= RAST_DRAGON_FIRE_HOLD)
    {
        cycle = true;
        skipY = (d->action1 == RAST_DRAGON_FIRE_HOLD);
    }
    else if (d->previousAction1 != 0u)
    {
        cycle = true;
    }

    if (!cycle)
    {
        int16_t mag;
        d->raw0C = 0;
        d->raw22 = (int16_t)(d->raw22 - 1);
        if (d->raw22 >= 0)
            return;
        mag = (int16_t)-d->raw22;
        if ((uint16_t)mag >= 12u)
        {
            d->raw22 = (int16_t)((next_rng(c) & 0x001Fu)+4u);
            return;
        }
        d->raw0C = kEe48NegativeSelector[(uint16_t)mag];
        return;
    }

    if (d->raw24 >= 6u)
        d->raw24 = 0u;
    if (!skipY)
        d->y = (int16_t)(d->y + kEe48YDelta[d->raw24]);
    d->raw0C = kEe48CycleSelector[d->raw24];
    d->raw24 = (uint16_t)(d->raw24 + 1u);
    if (d->raw24 >= 6u)
        d->raw24 = 0u;
}

static void helper_eecf(
    RastanDragonSchedulerContext *c, const RastanDcbView *p)
{
    RastanDragonPrivate *d = c->dragon;
    int16_t old = d->raw26;
    trace_addr(c, 0xEECFu);
    d->raw26 = (int16_t)(d->raw26 - 1);

    if (old > 0)
    {
        (void)aim_from_player(d, p);
        return;
    }

    if (old == 0)
    {
        uint16_t i = (uint16_t)(d->renderSelector >> 2);
        if (i > 4u)
            i = 4u;
        c->eecfCursor = kEecfStartCursor[i];
        c->eecfRemaining = 8u;
    }

    if (c->eecfCursor >= 12u)
        c->eecfCursor = 0u;
    d->renderSelector = kEecfSelectorStream[c->eecfCursor++];
    if (c->eecfRemaining != 0u)
        --c->eecfRemaining;
    if (c->eecfRemaining == 0u)
        d->raw26 = (int16_t)((next_rng(c) & 0x003Fu)+8u);
}

static RastanDragonHitResult apply_collision_damage(
    RastanDragonPrivate *d, RastanDragonCollisionKind kind, uint16_t cr)
{
    if (kind == RAST_DRAGON_COLLISION_PRIMARY)
        return Rastan_DragonApplyIncomingPrimaryHit(d, cr);
    return Rastan_DragonApplyIncomingHit(d, cr);
}

static RastanDragonScheduledStatus common_ef8f(
    RastanDcbIndex dcb, uint16_t q, const RastanDcbView *player,
    RastanDragonSchedulerContext *c, RastanDragonScheduledResult *r)
{
    RastanDragonHitResult h;
    uint16_t cr;
    (void)player;
    trace_addr(c, 0xEF8Fu);
    if (!c->render(dcb, q, c->dragon, c->renderUser))
        return RAST_DRAGON_SCHEDULED_DRAW_ERROR;

    trace_addr(c, 0xF001u);
    cr = c->collision(dcb, RAST_DRAGON_COLLISION_PRIMARY, c->dragon, c->collisionUser);
    ++r->collisionCalls;
    h = apply_collision_damage(c->dragon, RAST_DRAGON_COLLISION_PRIMARY, cr);
    if (h == RAST_DRAGON_HIT_NONE)
    {
        trace_addr(c, 0xF03Fu);
        cr = c->collision(dcb, RAST_DRAGON_COLLISION_SELECTOR, c->dragon, c->collisionUser);
        ++r->collisionCalls;
        h = apply_collision_damage(c->dragon, RAST_DRAGON_COLLISION_SELECTOR, cr);
    }

    if (h == RAST_DRAGON_HIT_NONE)
        return RAST_DRAGON_SCHEDULED_UPDATED;
    if (h == RAST_DRAGON_HIT_SURVIVED)
    {
        if (c->hitEffect)
            c->hitEffect(dcb, c->hitEffectUser);
        return RAST_DRAGON_SCHEDULED_UPDATED;
    }

    if (c->score)
        c->score(Rastan_DragonKillScoreUnits(), c->scoreUser);
    {
        RastanDragonDeathSpawn s = Rastan_DragonBeginDeath(c->dragon);
        RastanDcbIndex dd = Rastan_DcbAlloc(RAST_DCB_DRAGON_DEATH, s.x, s.y);
        c->deathDcb = dd;
        r->spawnedDeathDcb = dd;
        if (dd == RASTAN_DCB_INVALID_INDEX)
            return RAST_DRAGON_SCHEDULED_ALLOC_ERROR;
        {
            RastanDcbView deathOwner = Rastan_DcbRead(dd);
            /* $F08E/$F096: the subordinate timers live in the DCB itself. */
            deathOwner.step1 = s.timer2D19;
            deathOwner.step2 = s.timer2D91;
            Rastan_DcbWrite(dd, &deathOwner);
        }
        if (c->death)
            Rastan_DragonDeathInit(c->death);
    }
    return RAST_DRAGON_SCHEDULED_KILLED;
}

RastanDragonScheduledResult Rastan_DragonMasterScheduledStep(
    RastanDcbIndex dcb, uint16_t q, RastanDragonSchedulerContext *c)
{
    RastanDragonScheduledResult r = result0(RAST_DRAGON_SCHEDULED_UNSUPPORTED);
    RastanDcbView owner, player;
    RastanDragonPrivate *d;
    uint16_t rng = 0;
    bool breathWillUseRng;

    if (!c || !c->dragon || !c->rngNext || !c->render || !c->collision)
        return r;
    owner = Rastan_DcbRead(dcb);
    if (owner.type != RAST_DCB_DRAGON_MASTER)
        return r;
    d = c->dragon;
    if (d->masterDcb != dcb || !Rastan_DragonHandlerAddress(d->action1))
        return r;
    player = Rastan_DcbRead(0u);
    if (player.type != 0u)
        return r;

    trace_addr(c, 0xF7C3u);
    breathWillUseRng = ((int16_t)(d->breathCooldown - 1) < 0 &&
        d->action1 != RAST_DRAGON_DEATH &&
        Rastan_ModularAttackDistance(d->x, player.x) < 0x0050u);
    if (breathWillUseRng)
        rng = next_rng(c);
    (void)Rastan_DragonTickBreathHelper(d, player.x, player.y, rng);

    switch (d->action1)
    {
    case RAST_DRAGON_TRACK_IDLE:{
        RastanDragonHorizontalUpdate h;
        trace_addr(c, 0xEC87u);
        h = Rastan_DragonTrackHorizontal(d, player.x);
        if (h == RAST_DRAGON_HORIZONTAL_AWAY)
            (void)Rastan_DragonAdvanceTrackAnimation(d);
        else if (h == RAST_DRAGON_HORIZONTAL_TOWARD)
            (void)Rastan_DragonAdvanceTrackAnimationToward(d);
        helper_ee22(c);
        helper_ee48(c);
        helper_eecf(c, &player);
        r.status = common_ef8f(dcb, q, &player, c, &r);
        return r;
    }
    case RAST_DRAGON_START_FIRE:{
        RastanDragonStartFire s;
        RastanDcbIndex fd;
        trace_addr(c, 0xED24u);
        s = Rastan_DragonEnterStartFire(d);
        fd = Rastan_DcbAlloc(s.dcbType, s.spawnX, s.spawnY);
        c->fireDcb = fd;
        r.spawnedFireDcb = fd;
        if (fd == RASTAN_DCB_INVALID_INDEX)
        {
            r.status = RAST_DRAGON_SCHEDULED_ALLOC_ERROR;
            return r;
        }
        if (c->startFireEffect)
            c->startFireEffect(dcb, c->startFireEffectUser);
        helper_ee22(c);
        helper_ee48(c);
        r.status = common_ef8f(dcb, q, &player, c, &r);
        return r;
    }
    case RAST_DRAGON_FIRE_ACTIVE:
        trace_addr(c, 0xED55u);
        Rastan_DragonEnterFireActive(d);
        helper_ee22(c);
        helper_ee48(c);
        r.status = common_ef8f(dcb, q, &player, c, &r);
        return r;
    case RAST_DRAGON_FIRE_HOLD:
        trace_addr(c, 0xED5Du);
        (void)Rastan_DragonAdvanceFireHold(d, player.x);
        helper_ee48(c);
        helper_ee22(c);
        helper_eecf(c, &player);
        r.status = common_ef8f(dcb, q, &player, c, &r);
        return r;
    case RAST_DRAGON_RETURN_IDLE:
        trace_addr(c, 0xED85u);
        (void)Rastan_DragonAdvanceReturnIdle(d, player.x, player.y);
        helper_ee22(c);
        helper_ee48(c);
        helper_eecf(c, &player);
        r.status = common_ef8f(dcb, q, &player, c, &r);
        return r;
    case RAST_DRAGON_DEATH:
        trace_addr(c, 0xEE0Bu);
        Rastan_DragonAdvanceDeathState(d);
        helper_ee22(c);
        helper_ee48(c);
        helper_eecf(c, &player);
        r.status = common_ef8f(dcb, q, &player, c, &r);
        return r;
    default:
        r.status = RAST_DRAGON_SCHEDULED_INVALID_STATE; return r;
    }
}
