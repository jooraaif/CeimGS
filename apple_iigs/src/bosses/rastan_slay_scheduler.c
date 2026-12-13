/*
 CeimGS - Slay boss dispatch

 Coordinate native Slay action updates and associated services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_slay_scheduler.h"
#include "../enemies/rastan_resident_range.h"
#include <stddef.h>

static const uint16_t kPursueShapes[8]={0x0A10,0x0A10,0x0A11,0x0A11,0x0A12,0x0A12,0x0A13,0x0A13};
static const uint16_t kSwordSelectors[4]={2,4,6,8};

static uint16_t rng_next(RastanSlaySchedulerContext *c)
{
    return c->rng(c->rngUser);
}

static RastanSlayScheduledResult result0(RastanSlayScheduledStatus s)
{
    RastanSlayScheduledResult r = {0};
    r.status = s;
    return r;
}

static int render_tail(
    RastanDcbIndex d,
    uint16_t q,
    const RastanDcbView *s,
    uint16_t base,
    uint16_t secondary,
    RastanSlaySchedulerContext *c,
    RastanSlayScheduledResult *r)
{
    if (!c->draw(d, q, base, s->x, s->y, s->face, RAST_SLAY_COLLISION_BODY, c->drawUser))
        return 0;
    ++r->bodyDraws;
    /* $F1E1 always consumes the $F241 list, including selector zero ($0A0B).
  * Zero denotes the idle accessory list, not an absent draw. */
    if (!c->draw(d, q, secondary, s->x, s->y, s->face, RAST_SLAY_COLLISION_SWORD, c->drawUser))
        return 0;
    return 1;
}

static RastanSlayScheduledStatus accepted_hit(
    RastanDcbIndex d,
    RastanDcbView *s,
    uint16_t w,
    RastanSlaySchedulerContext *c)
{
    RastanSlayHitOutcome h = Rastan_SlayApplyAcceptedDamage(s, w);
    if (h == SLAY_HIT_NONE)
        return RAST_SLAY_SCHEDULED_UPDATED;
    if (h == SLAY_HIT_SURVIVED)
    {
        /* DCB2 $F15A/$F391 precede wave. */
        Rastan_DcbWrite(d, s);
        if (c->hitEffect)
            c->hitEffect(d, c->hitEffectUser);
        return RAST_SLAY_SCHEDULED_UPDATED;
    }
    Rastan_DcbWrite(d, s);
    if (c->kill)
        c->kill(d, Rastan_SlayKillScoreUnits(), c->killUser);
    return RAST_SLAY_SCHEDULED_KILLED;
}

static RastanSlayScheduledStatus body_hit(
    RastanDcbIndex d,
    RastanDcbView *s,
    RastanSlaySchedulerContext *c,
    RastanSlayScheduledResult *r)
{
    uint16_t w = c->collision(d, RAST_SLAY_COLLISION_BODY, s, s->x, s->y, 0, c->collisionUser);
    ++r->bodyCollisions;
    return accepted_hit(d, s, w, c);
}

static void face_toward_player(RastanDcbView *s, int16_t px)
{
    if ((uint16_t)px >= (uint16_t)s->x)
    {
        s->xtra1 = 2;
        s->face = 0x8000;
    }
    else
    {
        s->xtra1 = (uint16_t)(int16_t)-2;
        s->face = 0;
    }
}

/* $F3CC: face close targets immediately; only a 1/32 RNG event changes XTRA1. */
static void pursuit_steer(RastanDcbView *s, int16_t px, RastanSlaySchedulerContext *c)
{
    int32_t dx = (int32_t)(uint16_t)px - (uint16_t)s->x;
    if (dx >= 0 && dx < 48)
        s->face = 0x8000;
    else if (dx < 0 && dx >= -48)
        s->face = 0;
    else
        s->face = ((int16_t)s->xtra1 < 0) ? 0 : 0x8000;
    if ((rng_next(c) & 0x001Fu) == 0)
        face_toward_player(s, px);
}

static int orb_phase_shape(uint16_t phase)
{
    static const uint16_t a[3] = {0x0A19, 0x0A1A, 0x0A1B};
    return a[phase % 3];
}

static RastanSlayScheduledStatus orbs_first(
    RastanDcbIndex d,
    uint16_t q,
    RastanDcbView *target,
    RastanSlaySchedulerContext *c,
    RastanSlayScheduledResult *r)
{
    uint16_t words[4] = {0, 0, 0, 0};
    uint16_t oldPhase = c->orbs->shapePhase;
    unsigned ch, i;
    uint16_t shape;
    for (ch = 4; ch-- > 0;)
        if (c->orbs->timer[ch] == 1)
            words[ch] = rng_next(c);
    Rastan_SlayTickOrbTimers(c->orbs, words);
    shape = (uint16_t)orb_phase_shape(oldPhase);
    /* $F46E starts X=$16 and decrements twice: last orb slot first. */
    for (ch = 4; ch-- > 0;)
        for (i = 3; i-- > 0;)
        {
            RastanSlayOrb *o = &c->orbs->orb[ch][i];
            int16_t ox, oy;
            uint16_t ignored;
            if (!o->active || (uint16_t)o->x >= 0x8000u)
                continue;
            ox = o->x;
            oy = o->y;
            if (!c->draw(d, 0, shape, ox, oy, 0, RAST_SLAY_COLLISION_ORB, c->drawUser))
                return RAST_SLAY_SCHEDULED_DRAW_ERROR;
            ++r->orbDraws;
            ignored = c->collision(d, RAST_SLAY_COLLISION_ORB, target, ox, oy, (uint16_t)(ch * 3 + i), c->collisionUser);
            (void)ignored;
            ++r->orbCollisions;
            /* retail movement is after both draw and collision */
            o->x = (int16_t)(o->x + (i == 0 ? -1 : (i == 2 ? 1 : 0)));
            o->y = (int16_t)(o->y + (i == 1 ? 4 : 6));
            if ((uint16_t)o->y >= 0x0200u)
            {
                o->x = -1;
                o->active = false;
            }
        }
    (void)q;
    return RAST_SLAY_SCHEDULED_UPDATED;
}

static RastanSlayScheduledStatus action2(
    RastanDcbIndex d,
    uint16_t q,
    RastanDcbView *s,
    uint16_t base,
    RastanDcbView *p,
    RastanSlaySchedulerContext *c,
    RastanSlayScheduledResult *r)
{
    uint16_t secondary = 0;
    if (s->action2 == 0)
    {
        int16_t dx = (int16_t)(p->x - s->x), dy = (int16_t)(p->y - s->y);
        RastanSlaySwordChoice choice = Rastan_SlayChooseSword(dx, dy, 0);
        if (choice != SLAY_SWORD_NONE)
        {
            choice = Rastan_SlayChooseSword(dx, dy, rng_next(c));
            s->action1 = SLAY_GROUND_ATTACK_BASE;
            s->xtra4 = 0;
            Rastan_SlayBeginSword(s, choice);
            if (choice == SLAY_SWORD_AIR_BASE)
                base = 0x0A15;
        }
    }
    else if (s->action2 == 2)
    {
        if (s->step2 >= 4)
        {
            s->y = (int16_t)(s->y - (int16_t)s->xtra4);
            s->step2 = 0;
            s->action2 = 0;
            s->action1 = SLAY_FLIGHT_ASCEND_6;
            s->step1 = 0;
            /* $F0DD..$F104 retries until facing clears the authored arena edge.
    * The released loop has no32-attempt escape; retain every RNG retry. */
            for (; ;)
            {
                uint16_t w = rng_next(c);
                if ((w & 0x8000u) == 0)
                    s->xtra1 = (uint16_t)(-(int16_t)s->xtra1);
                if (((int16_t)s->xtra1 < 0 && (uint16_t)s->x >= 0x40u) || ((int16_t)s->xtra1 >= 0 && (uint16_t)s->x <= 0xC0u))
                    break;
            }
            base = 0x0A10;
        }
        else
        {
            uint16_t w = c->collision(d, RAST_SLAY_COLLISION_SWORD, s, s->x, s->y, s->step2, c->collisionUser);
            ++r->swordCollisions;
            RastanSlayScheduledStatus st = accepted_hit(d, s, w, c);
            if (st != RAST_SLAY_SCHEDULED_UPDATED)
                return st;
            secondary = kSwordSelectors[s->step2];
            ++s->step2;
        }
    }
    else
        return RAST_SLAY_SCHEDULED_INVALID_STATE;
    if (!render_tail(d, q, s, base, secondary, c, r))
        return RAST_SLAY_SCHEDULED_DRAW_ERROR;
    return RAST_SLAY_SCHEDULED_UPDATED;
}

RastanSlayScheduledResult Rastan_SlayScheduledStep(
    RastanDcbIndex d,
    uint16_t q,
    RastanSlaySchedulerContext *c)
{
    RastanSlayScheduledResult r = result0(RAST_SLAY_SCHEDULED_UNSUPPORTED);
    RastanDcbView s, p;
    RastanSlayScheduledStatus st;
    unsigned guard = 0;
    if (!c || !c->orbs || !c->swoopTarget || !c->rng || !c->ground || !c->collision || !c->draw)
        return r;
    s = Rastan_DcbRead(d);
    if (s.type != SLAY_DCB_TYPE || !Rastan_SlayHandlerAddress(s.action1) || (s.action2 != 0 && s.action2 != 2))
        return r;
    p = Rastan_DcbRead(0);
    if (p.type != 0)
        return r;
    st = orbs_first(d, q, &s, c, &r);
    if (st != RAST_SLAY_SCHEDULED_UPDATED)
    {
        r.status = st;
        return r;
    }
    /* DCB2 $F46B STZ DP42 unconditionally, even with no active orbs.
  * All following boss composite submissions use this live selector. */
    q = 0u;
    while (guard++ < 12)
    {
        uint16_t base = 0x0A14;
        switch (s.action1)
        {
            case SLAY_GROUND_ATTACK_BASE:
                st = body_hit(d, &s, c, &r);
                if (st != RAST_SLAY_SCHEDULED_UPDATED)
                    goto done;
                st = action2(d, q, &s, 0x0A10, &p, c, &r);
                goto done;
            case SLAY_AIR_ATTACK_BASE:
                st = body_hit(d, &s, c, &r);
                if (st != RAST_SLAY_SCHEDULED_UPDATED)
                    goto done;
                st = action2(d, q, &s, 0x0A15, &p, c, &r);
                goto done;
            case SLAY_PURSUE:
            {
                if (s.action2 == 0)
                {
                    uint16_t dx = Rastan_ModularAttackDistance(s.x, p.x);
                    if (dx >= 64u && (rng_next(c) & 0x00F0u) == 0)
                    {
                        face_toward_player(&s, p.x);
                        s.step1 = 0;
                        s.action1 = SLAY_TAKEOFF_ANIM;
                        continue;
                    }
                }
                {
                    bool reversed = false;
                    if ((int16_t)s.xtra1 < 0)
                    {
                        if ((uint16_t)s.x < 0x20)
                        {
                            s.xtra1 = (uint16_t)(-(int16_t)s.xtra1);
                            s.face = 0x8000;
                            reversed = true;
                        }
                    }
                    else if ((uint16_t)s.x >= 0xE0)
                    {
                        s.xtra1 = (uint16_t)(-(int16_t)s.xtra1);
                        s.face = 0;
                        reversed = true;
                    }
                    if (!reversed)
                    {
                        if ((uint16_t)p.y < 0x0188u && (uint16_t)s.y >= 0x0187u && (rng_next(c) & 0x0700u) == 0)
                        {
                            s.action1 = SLAY_LEAP_ASCEND_8;
                            s.step1 = 0;
                            continue;
                        }
                        if ((uint16_t)p.y >= 0x0188u && (uint16_t)s.y < 0x0187u && (rng_next(c) & 0x0700u) == 0)
                        {
                            s.action1 = SLAY_FALL_LAND;
                            s.step1 = 0;
                            continue;
                        }
                        s.x = (int16_t)(s.x + (int16_t)s.xtra1);
                    }
                }
                st = body_hit(d, &s, c, &r);
                if (st != RAST_SLAY_SCHEDULED_UPDATED)
                    goto done;
                pursuit_steer(&s, p.x, c);
                {
                    uint16_t old = s.step1;
                    s.step1 = (uint16_t)(old + 1);
                    if (old == 7)
                        s.step1 = 0;
                    base = kPursueShapes[old & 7];
                }
                st = action2(d, q, &s, base, &p, c, &r);
                goto done;
            }
            case SLAY_FLIGHT_ASCEND_6:
                if (s.step1 >= 6)
                {
                    s.action1 = SLAY_FLIGHT_DESCEND_6;
                    s.step1 = 0;
                    continue;
                }
                st = body_hit(d, &s, c, &r);
                if (st != RAST_SLAY_SCHEDULED_UPDATED)
                    goto done;
                Rastan_SlayAdvanceAscend6(&s);
                if (!render_tail(d, q, &s, 0x0A14, 0, c, &r))
                    st = RAST_SLAY_SCHEDULED_DRAW_ERROR;
                else
                    st = RAST_SLAY_SCHEDULED_UPDATED;
                goto done;
            case SLAY_FLIGHT_DESCEND_6:
                if (s.step1 >= 6)
                {
                    s.action1 = SLAY_PURSUE;
                    s.step1 = 0;
                    s.face = ((int16_t)s.xtra1 < 0) ? 0 : 0x8000;
                    continue;
                }
                st = body_hit(d, &s, c, &r);
                if (st != RAST_SLAY_SCHEDULED_UPDATED)
                    goto done;
                Rastan_SlayAdvanceDescend6(&s);
                if (!render_tail(d, q, &s, 0x0A14, 0, c, &r))
                    st = RAST_SLAY_SCHEDULED_DRAW_ERROR;
                else
                    st = RAST_SLAY_SCHEDULED_UPDATED;
                goto done;
            case SLAY_FALL_LAND:
            {
                int16_t raw = 0;
                bool carry = c->ground(d, &s, &raw, c->groundUser);
                if (carry)
                {
                    Rastan_SlayApplyFallGround(&s, true, raw);
                    continue;
                }
                st = body_hit(d, &s, c, &r);
                if (st != RAST_SLAY_SCHEDULED_UPDATED)
                    goto done;
                Rastan_SlayApplyFallGround(&s, false, raw);
                if (!render_tail(d, q, &s, 0x0A14, 0, c, &r))
                    st = RAST_SLAY_SCHEDULED_DRAW_ERROR;
                else
                    st = RAST_SLAY_SCHEDULED_UPDATED;
                goto done;
            }
            case SLAY_LEAP_ASCEND_8:
                if (s.step1 >= 8)
                {
                    s.action1 = SLAY_PURSUE;
                    s.step1 = 0;
                    continue;
                }
                Rastan_SlayAdvanceStrongAscent8(&s);
                st = body_hit(d, &s, c, &r);
                if (st != RAST_SLAY_SCHEDULED_UPDATED)
                    goto done;
                if (!render_tail(d, q, &s, 0x0A14, 0, c, &r))
                    st = RAST_SLAY_SCHEDULED_DRAW_ERROR;
                else
                    st = RAST_SLAY_SCHEDULED_UPDATED;
                goto done;
            case SLAY_INTRO:
            {
                uint16_t shape = 0;
                uint16_t rw[4] = {0, 0, 0, 0};
                if (s.step1 == 48)
                    for (unsigned i = 4; i-- > 0;)
                        rw[i] = rng_next(c);
                RastanSlayStateUpdate u = Rastan_SlayAdvanceIntro(&s, c->orbs, rw, &shape);
                if (u == SLAY_STATE_TRANSITION)
                    continue;
                if (shape)
                {
                    if (!c->draw(d, q, shape, s.x, s.y, s.face, RAST_SLAY_COLLISION_BODY, c->drawUser))
                        st = RAST_SLAY_SCHEDULED_DRAW_ERROR;
                    else
                    {
                        ++r.bodyDraws;
                        st = RAST_SLAY_SCHEDULED_UPDATED;
                    }
                }
                else
                    st = RAST_SLAY_SCHEDULED_UPDATED;
                goto done;
            }
            case SLAY_TAKEOFF_ANIM:
                st = body_hit(d, &s, c, &r);
                if (st != RAST_SLAY_SCHEDULED_UPDATED)
                    goto done;
                face_toward_player(&s, p.x);
            {
                uint16_t sec = Rastan_SlayAdvanceTakeoff(&s);
                if (!render_tail(d, q, &s, 0x0A14, sec, c, &r))
                    st = RAST_SLAY_SCHEDULED_DRAW_ERROR;
                else
                    st = RAST_SLAY_SCHEDULED_UPDATED;
            }
                goto done;
            case SLAY_CLIMB_TO_HOVER:
                st = body_hit(d, &s, c, &r);
                if (st != RAST_SLAY_SCHEDULED_UPDATED)
                    goto done;
                face_toward_player(&s, p.x);
            {
                uint16_t old = s.step1, sec = (uint16_t)(0x12u + 2u*(old & 3u));
                uint16_t rw = ((uint16_t)((uint16_t)s.y - 6u) < 0x0148u) ? rng_next(c) : 0;
                Rastan_SlayAdvanceClimb(&s, rw);
                if (!render_tail(d, q, &s, 0x0A14, sec, c, &r))
                    st = RAST_SLAY_SCHEDULED_DRAW_ERROR;
                else
                    st = RAST_SLAY_SCHEDULED_UPDATED;
            }
                goto done;
            case SLAY_HOVER:
                st = body_hit(d, &s, c, &r);
                if (st != RAST_SLAY_SCHEDULED_UPDATED)
                    goto done;
                face_toward_player(&s, p.x);
            {
                uint16_t sec = (uint16_t)(0x12u + 2u*(s.step1 & 3u));
                Rastan_SlayAdvanceHover(&s, c->swoopTarget, p.x, p.y);
                if (!render_tail(d, q, &s, 0x0A14, sec, c, &r))
                    st = RAST_SLAY_SCHEDULED_DRAW_ERROR;
                else
                    st = RAST_SLAY_SCHEDULED_UPDATED;
            }
                goto done;
            case SLAY_SWOOP:
                st = body_hit(d, &s, c, &r);
                if (st != RAST_SLAY_SCHEDULED_UPDATED)
                    goto done;
            {
                uint16_t sec = (uint16_t)(0x12u + 2u*(s.step1 & 3u));
                Rastan_SlayAdvanceSwoop(&s, p.x, p.y);
                if (!render_tail(d, q, &s, 0x0A14, sec, c, &r))
                    st = RAST_SLAY_SCHEDULED_DRAW_ERROR;
                else
                    st = RAST_SLAY_SCHEDULED_UPDATED;
            }
                goto done;
            default:
                st = RAST_SLAY_SCHEDULED_INVALID_STATE;
                goto done;
        }
    }
    st = RAST_SLAY_SCHEDULED_INVALID_STATE;
done:
    if (st != RAST_SLAY_SCHEDULED_KILLED)
        Rastan_DcbWrite(d, &s);
    r.status = st;
    return r;
}

