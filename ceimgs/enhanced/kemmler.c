/*
 CeimGS - Enhanced Kemmler behavior

 Native-reference and evasive personalities, with post-shot retreat tactics.
 See LEGAL.md for copyright and licensing information.
*/

#include "kemmler.h"

void CeimGS_KemmlerObserve(CeimGSKemmlerActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer)
{
    if (!actors || dcb == 0u || (dcb & 1u) != 0u || dcb / 2u >= CEIMGS_WING_ACTOR_SLOTS)
        return;

    CeimGSKemmlerActor *a = &actors[dcb / 2u];

    if (!a->valid || timer == 0xFFFFu || frame != (uint16_t)(a->frame + 1u) ||
        timer != (uint16_t)(a->timer - 1u))
    {
        unsigned usage[2] = {0};
        const unsigned limit = Rastan_DcbHighWaterCount();

        for (unsigned slot = 1u; slot < limit && slot < CEIMGS_WING_ACTOR_SLOTS; ++slot)
        {
            const CeimGSKemmlerActor *peer = &actors[slot];

            if (slot == dcb / 2u || !peer->valid ||
                (peer->frame != frame && peer->frame != (uint16_t)(frame - 1u)))
                continue;

            const RastanDcbView live = Rastan_DcbRead((RastanDcbIndex)(slot * 2u));

            if (live.type == RAST_CHIMERA_TYPE && live.life && live.timer == peer->timer)
                ++usage[peer->evasive != 0u];
        }

        *a = (CeimGSKemmlerActor){0};
        a->valid = 1u;
        seed ^= UINT32_C(0xE7826D15);
        a->evasive = usage[0] == usage[1] ?
            CeimGS_WingedManSeed((uint16_t)seed, (uint16_t)(seed >> 16u), frame, dcb) & 1u :
            (unsigned)(usage[1] < usage[0]);
    }

    a->frame = frame;
    a->timer = timer;
}

/* Probe the original 5-rise/6-fall arc on a copy, using the native
 * movement handlers. The real actor is only committed after clearance. */
static bool retreat_arc(const RastanDcbView *v, int16_t direction,
    uint16_t cameraX, const RastanTerrainProbeOps *terrain)
{
    if (!terrain || !terrain->surface368C || !terrain->clearance36F9 ||
        !terrain->clearance3750 || (uint16_t)v->y < 32u)
        return false;

    const int32_t x = (uint16_t)v->x, end = x + 33 * direction;

    if (x - cameraX < 16 || x - cameraX > 144 || end < 8 || end > 65527 ||
        end - cameraX < 16 || end - cameraX > 144)
        return false;

    RastanDcbView arc = *v;
    arc.xtra1 = (uint16_t)direction;
    arc.action1 = RAST_CHIMERA_LEAP_RISE;
    arc.step1 = 0u;

    const RastanTerrainClearanceFn clear = direction > 0 ? terrain->clearance36F9 : terrain->clearance3750;

    for (unsigned i = 0u; i <= 11u; ++i)
    {
        RastanDcbView flat = arc;
        flat.y = v->y;

        if (Rastan_ResidentGroundClassify(&flat, terrain).a != RAST_GROUND_ADVANCE)
            return false;

        const RastanTerrainProbeSetup setup = Rastan_ResidentGroundProbeSetup(&arc);
        if (!clear(&setup, 0, terrain->user))
            return false;

        if (i < 5u)
            Rastan_ChimeraAdvanceLeapRise(&arc);
        else if (i < 11u)
        {
            if (i == 5u)
            {
                arc.action1 = RAST_CHIMERA_LEAP_FALL;
                arc.step1 = 0u;
            }

            Rastan_ChimeraAdvanceLeapFall(&arc);
        }
    }

    return true;
}

void CeimGS_KemmlerPrepare(CeimGSKemmlerActor *a, RastanDcbView *v,
    const RastanDcbView *player, uint16_t cameraX, const RastanTerrainProbeOps *terrain)
{
    if (!a || !a->valid || !a->evasive || !v || !player || v->type != RAST_CHIMERA_TYPE ||
        v->action1 != RAST_CHIMERA_GROUND_MOVE || v->action2 != 0u)
        return;

    if (!player->life || player->action1 == 0x18u)
    {
        a->pending = 0u;
        a->walkTicks = 0u;
        return;
    }

    const int16_t toward = (uint16_t)player->x > (uint16_t)v->x ? 1 :
        (uint16_t)player->x < (uint16_t)v->x ? -1 : ((v->face & 0x8000u) ? 1 : -1);

    if (a->pending)
    {
        a->pending = 0u;
        a->walkTicks = CEIMGS_KEMMLER_WALK_TICKS;
        const int16_t away = (int16_t)-toward;

        if (retreat_arc(v, away, cameraX, terrain))
        {
            v->xtra1 = (uint16_t)away;
            Rastan_ChimeraSyncFace(v);
            v->action1 = RAST_CHIMERA_LEAP_RISE;
            v->step1 = 0u;
        }

        return; /* blocked: walk, never force a leap through terrain */
    }

    /* Walk back into range at native speed after the retreat; the
     * terrain classifier still decides whether the movement is possible. */
    if (a->walkTicks && a->walkTicks % 4u == 0u)
        v->xtra1 = (uint16_t)toward;
}

bool CeimGS_KemmlerAllowAttack(const CeimGSKemmlerActor *a)
{
    return !a || !a->valid || !a->evasive || (!a->pending && !a->walkTicks);
}

void CeimGS_KemmlerFired(CeimGSKemmlerActor *a)
{
    if (a && a->valid && a->evasive)
        a->fired = 1u;
}

void CeimGS_KemmlerAfterStep(CeimGSKemmlerActor *a,
    const RastanDcbView *before, const RastanDcbView *after)
{
    if (!a || !a->valid || !a->evasive || !before || !after ||
        before->type != RAST_CHIMERA_TYPE || after->type != before->type)
        return;

    if (before->action1 == RAST_CHIMERA_FIREBALL_ATTACK && before->action2 != 0u &&
        before->step2 == RAST_CHIMERA_ATTACK_TICKS && after->action2 == 0u &&
        after->action1 == RAST_CHIMERA_GROUND_MOVE)
    {
        a->pending = a->fired;
        a->fired = 0u;
    }
    else if (a->walkTicks && before->action1 == RAST_CHIMERA_GROUND_MOVE &&
             after->action1 == RAST_CHIMERA_GROUND_MOVE && after->action2 == 0u)
        --a->walkTicks;
}
