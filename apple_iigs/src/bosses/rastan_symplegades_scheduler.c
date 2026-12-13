/*
 CeimGS - Symplegades boss dispatch

 Coordinate the original Symplegades action sequence and services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_symplegades_scheduler.h"

#include <string.h>

static RastanSymScheduledResult result0(RastanSymScheduledStatus s)
{
    RastanSymScheduledResult r;
    memset(&r, 0, sizeof(r));
    r.status = s;
    return r;
}

static void face_player(RastanDcbView *b, int16_t px)
{
    if ((uint16_t)px >= (uint16_t)b->x)
    {
        b->xtra1 = 2u;
        b->face = 0x8000u;
    }
    else
    {
        b->xtra1 = 0xFFFEu;
        b->face = 0u;
    }
}

static RastanSymScheduledStatus body_hit(
    RastanDcbIndex d, RastanDcbView *b, RastanSymplegadesSchedulerContext *c,
    RastanSymScheduledResult *r)
{
    RastanSymRawWork w = Rastan_SymplegadesBuildBodyWork(b);
    uint16_t cr = c->collision(d, RAST_SYM_COLLISION_BODY, 0xFFFFu, b, &w, c->collisionUser);
    RastanSymBodyHitOutcome h;
    ++r->bodyCollisions;
    h = Rastan_SymplegadesApplyAcceptedDamage(b, cr);
    if (h == RAST_SYM_BODY_HIT_KILLED)
    {
        Rastan_DcbWrite(d, b);
        if (c->kill)
            c->kill(d, Rastan_SymplegadesKillScoreUnits(), c->killUser);
        return RAST_SYM_SCHEDULED_KILLED;
    }
    if (h == RAST_SYM_BODY_HIT_SURVIVED)
    {
        /* DCB3 $EEFC stores LIFE before $EF09 wave. */
        Rastan_DcbWrite(d, b);
        if (c->hitEffect)
            c->hitEffect(d, c->hitEffectUser);
    }
    return RAST_SYM_SCHEDULED_UPDATED;
}

static bool draw_plan(RastanDcbIndex d, uint16_t q, const RastanDcbView *b,
                      uint16_t selector, RastanSymplegadesSchedulerContext *c,
                      RastanSymScheduledResult *r)
{
    RastanSymRenderPlan p = Rastan_SymplegadesBuildRenderPlan(selector, b->face);
    for (uint16_t i = 0; i < p.count; ++i)
    {
        if (!c->draw(d, q, p.shape[i], b->x, b->y, c->drawUser))
            return false;
        ++r->draws;
    }
    return true;
}

static RastanSymScheduledStatus cycle_first(
    RastanDcbIndex d, uint16_t q, RastanDcbView *b, RastanDcbView *p,
    RastanSymplegadesSchedulerContext *c, RastanSymScheduledResult *r)
{
    RastanSymBolt before[RAST_SYMPLEGADES_BOLT_COUNT];
    RastanSymCycleEvent e;
    if(b->xtra2==5u)face_player(b,p->x); /* shipping faces before the old-value CMP==5 seed */
    memcpy(before, c->bolts->bolt, sizeof(before));
    e = Rastan_SymplegadesTickCycle(b, c->bolts);
    if (e == RAST_SYM_CYCLE_VOLLEY_ACTIVE || e == RAST_SYM_CYCLE_VOLLEY_ENDED)
    {
        uint16_t shape = Rastan_SymplegadesBoltShape(c->frameCounter);
        for (uint16_t i = RAST_SYMPLEGADES_BOLT_COUNT; i-- > 0;)
        {
            RastanSymRawWork w;
            uint16_t cr;
            if (!before[i].active || (uint16_t)before[i].x >= 0x8000u)
                continue;
            /* $F005 updates stored X/Y first but restores old X/Y for draw/collision. */
            if (!c->draw(d, q, shape, before[i].x, before[i].y, c->drawUser))
                return RAST_SYM_SCHEDULED_DRAW_ERROR;
            ++r->draws;
            w = Rastan_SymplegadesBuildBoltWork(&before[i]);
            cr = c->collision(d, RAST_SYM_COLLISION_BOLT, i, b, &w, c->collisionUser);
            ++r->boltCollisions;
            Rastan_SymplegadesApplyBoltCollision(&c->bolts->bolt[i], cr);
        }
    }
    return RAST_SYM_SCHEDULED_UPDATED;
}

RastanSymScheduledResult Rastan_SymplegadesScheduledStep(
    RastanDcbIndex d, uint16_t q, RastanSymplegadesSchedulerContext *c)
{
    RastanSymScheduledResult r = result0(RAST_SYM_SCHEDULED_UNSUPPORTED);
    RastanDcbView b, p;
    RastanSymScheduledStatus st;
    unsigned guard = 0;
    if (!c || !c->bolts || !c->rngNext || !c->roamTerrain ||
       !c->fallGround || !c->collision || !c->draw)return r;
    b = Rastan_DcbRead(d);
    if (b.type != RAST_DCB_SYMPLEGADES || !Rastan_SymplegadesHandlerAddress(b.action1))
        return r;
    p = Rastan_DcbRead(0);
    if (p.type != 0u)
        return r;

    /* $F005 clears DP42 only on entry to the active volley, including
     * its final update. All subsequent boss draws inherit that selector. */
    if (b.xtra2 == 0u)
        q = 0u;
    st = cycle_first(d, q, &b, &p, c, &r);
    if (st != RAST_SYM_SCHEDULED_UPDATED)
    {
        r.status = st;
        return r;
    }

    while (guard++ < 8u)
    {
        switch (b.action1)
        {
        case RAST_SYM_ROAM:{
            uint16_t sel;
            bool one32;
            (void)Rastan_SymplegadesTryBeginTeleport(&b,p.x,p.action1); /* still completes this ROAM frame */
            Rastan_SymplegadesApplyRoamGroundResult(&b, c->roamTerrain(d, &b, c->roamTerrainUser));
            st = body_hit(d, &b, c, &r);
            if (st != RAST_SYM_SCHEDULED_UPDATED)
                goto done;
            one32 = (c->rngNext(c->rngUser) & 0x001Fu) == 0u;
            Rastan_SymplegadesUpdateFacingEF34(&b, p.x, one32);
            sel = Rastan_SymplegadesAdvanceRoamFrame(&b);
            st = draw_plan(d, q, &b, sel, c, &r) ? RAST_SYM_SCHEDULED_UPDATED : RAST_SYM_SCHEDULED_DRAW_ERROR;
            goto done;
        }
        case RAST_SYM_CAST:{
            uint16_t sel = Rastan_SymplegadesCastSelector(&b);
            (void)Rastan_SymplegadesAdvanceCast(&b);
            st = draw_plan(d, q, &b, sel, c, &r) ? RAST_SYM_SCHEDULED_UPDATED : RAST_SYM_SCHEDULED_DRAW_ERROR;
            goto done;
        }
        case RAST_SYM_INTRO:{
            uint16_t shape = 0;
            RastanSymIntroUpdate u = Rastan_SymplegadesAdvanceIntro(&b, &shape);
            if (u == RAST_SYM_INTRO_ENTER_FALL)
                continue;
            if (u == RAST_SYM_INTRO_DRAW_FRAME)
            {
                if (!c->draw(d, q, shape, b.x, b.y, c->drawUser))
                    st = RAST_SYM_SCHEDULED_DRAW_ERROR;
                else
                {
                    ++r.draws;
                    st = RAST_SYM_SCHEDULED_UPDATED;
                }
            }
            else
                st = RAST_SYM_SCHEDULED_UPDATED;
            goto done;
        }
        case RAST_SYM_FALL_LAND:{
            int16_t raw = 0;
            bool carry = c->fallGround(d, &b, &raw, c->fallGroundUser);
            if (carry)
            {
                Rastan_SymplegadesApplyFallGround(&b, true, raw);
                continue;
            }
            st = body_hit(d, &b, c, &r);
            if (st != RAST_SYM_SCHEDULED_UPDATED)
                goto done;
            Rastan_SymplegadesApplyFallGround(&b, false, raw);
            st = draw_plan(d, q, &b, 0u, c, &r) ? RAST_SYM_SCHEDULED_UPDATED : RAST_SYM_SCHEDULED_DRAW_ERROR;
            goto done;
        }
        case RAST_SYM_TELEPORT:{
            RastanSymTeleportUpdate u = Rastan_SymplegadesAdvanceTeleport(&b, p.x, c->frameCounter);
            if (u == RAST_SYM_TELEPORT_CONTINUE_VISIBLE)
            {
                uint16_t sel = Rastan_SymplegadesTeleportRenderSelector(&b);
                st = draw_plan(d, q, &b, sel, c, &r) ? RAST_SYM_SCHEDULED_UPDATED : RAST_SYM_SCHEDULED_DRAW_ERROR;
            }
            else
                st = RAST_SYM_SCHEDULED_UPDATED;
            goto done;
        }
        default: st = RAST_SYM_SCHEDULED_INVALID_STATE; goto done;
        }
    }
    st = RAST_SYM_SCHEDULED_INVALID_STATE;
done:
    if (st != RAST_SYM_SCHEDULED_KILLED)
        Rastan_DcbWrite(d, &b);
    r.status = st;
    return r;
}

