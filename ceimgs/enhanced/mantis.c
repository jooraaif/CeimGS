/*
 CeimGS - Enhanced Mantis behavior

 Ranged enemy personalities, positioning and volley admission.
 See LEGAL.md for copyright and licensing information.
*/

#include "mantis.h"

static int32_t distance32(int32_t d)
{
    return d < 0 ? -d : d;
}

void CeimGS_MantisObserve(CeimGSMantisActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer)
{
    if (!actors || dcb == 0u || (dcb & 1u) != 0u || dcb / 2u >= CEIMGS_WING_ACTOR_SLOTS)
        return;

    if (timer == 0xFFFFu)
        actors[dcb / 2u].valid = 0u;

    CeimGS_EnemyPersonalityObserve(actors, seed ^ UINT32_C(0x43F92D17),
        frame, dcb, timer, RAST_MANY_ARMED_BUG_TYPE);
}

void CeimGS_MantisSteer(CeimGSMantisActor *a, RastanDcbView *v,
    const RastanDcbView *player, uint16_t cameraX, int16_t playerDx,
    const RastanTerrainProbeOps *terrain)
{
    if (!a || !a->valid || !v || !player || v->type != RAST_MANY_ARMED_BUG_TYPE ||
        !player->life || player->action1 == 0x18u || v->action1 != 2u ||
        (v->action2 != 0u && v->action2 != 4u && v->action2 != 8u) ||
        (v->xtra1 != 2u && v->xtra1 != 0xFFFEu) || a->tactic == CEIMGS_WING_PURSUER)
        return;

    const int32_t dx = (int32_t)(uint16_t)player->x - (uint16_t)v->x;
    const int32_t dy = (int32_t)(uint16_t)player->y - (uint16_t)v->y;
    const int32_t local = (int32_t)(uint16_t)v->x - cameraX;
    const int32_t dist = distance32(dx);
    const int toward = dx < 0 ? -2 : 2;
    int direction = toward;
    bool retreat = false;

    if (a->retreat)
    {
        const unsigned remaining = a->retreat--;

        if (remaining % 4u != 0u)
            return;

        retreat = true;
    }
    else
    {
        if (a->age % 6u != 0u || dist <= 4)
            return;

        switch (a->tactic)
        {
            case CEIMGS_WING_IMPATIENT: /* Marksman */
                if (dist < 42 && distance32(dy) < 50)
                    retreat = true;
                else if (dist <= 72)
                    return; /* allow native motion within the band */
                break;

            case CEIMGS_WING_INTERCEPTOR:
            {
                const int32_t motion = playerDx < -4 ? -4 : playerDx > 4 ? 4 : playerDx;

                if (dist >= 28)
                    direction = dx + motion * 6 < 0 ? -2 : 2;

                break;
            }

            case CEIMGS_WING_OPPORTUNIST: /* Skirmisher */
            case CEIMGS_WING_AMBUSHER: /* Trickster */
                break;

            default:
                return;
        }
    }

    if (local < 8 || local > 152)
        return;

    if (retreat)
    {
        direction = -toward;

        if ((direction < 0 && local <= 24) || (direction > 0 && local >= 120))
            return;

        /* Deliberate retreat must have ordinary ground clearance.
         * Do not turn a firing reposition into an artificial cliff dive. */
        if (!terrain)
            return;

        RastanDcbView probe = *v;
        probe.xtra1 = (uint16_t)(int16_t)direction;

        if (Rastan_ResidentGroundClassify(&probe, terrain).a != RAST_GROUND_ADVANCE)
            return;
    }

    v->xtra1 = (uint16_t)(int16_t)direction;
}

bool CeimGS_MantisAdmitAttack(CeimGSMantisActor *a, const RastanDcbView *v,
    const RastanDcbView *player, uint16_t nativeRoll, uint32_t seed,
    RastanDcbIndex dcb, int16_t playerDx)
{
    const bool native = (nativeRoll & 15u) == 0u;

    if (!a || !a->valid || a->tactic == CEIMGS_WING_PURSUER)
        return native;

    if (!v || !player || v->type != RAST_MANY_ARMED_BUG_TYPE || !player->life ||
        player->action1 == 0x18u || v->action1 != 2u ||
        (v->action2 != 0u && v->action2 != 4u) || a->retreat)
        return false;

    const int32_t dx = (int32_t)(uint16_t)player->x - (uint16_t)v->x;
    const int32_t dist = distance32(dx);

    if (dist >= 100 || distance32((int32_t)(uint16_t)player->y - (uint16_t)v->y) >= 100)
        return false;

    switch (a->tactic)
    {
        case CEIMGS_WING_IMPATIENT: /* Marksman */
            return native && (dist >= 34 || dist < 16);

        case CEIMGS_WING_INTERCEPTOR:
            /* An advancing player may provoke an earlier volley, still inside
         * the native 100-unit envelope; independent tactical randomness. */
            if (native)
                return true;

            if (dist >= 48 && ((dx > 0 && playerDx < 0) || (dx < 0 && playerDx > 0)))
            {
                seed ^= UINT32_C(0x91E10DA5);
                return (CeimGS_WingedManSeed((uint16_t)seed, (uint16_t)(seed >> 16u),
                    a->frame, dcb) & 15u) == 0u;
            }

            return false;

        case CEIMGS_WING_AMBUSHER: /* Trickster */
            if (!native)
                return false;

            if (dist >= 24 && dist < 80 && (a->approaches++ & 1u) == 0u)
            {
                a->retreat = 12u;
                return false;
            }

            return true;

        case CEIMGS_WING_OPPORTUNIST: /* Skirmisher */
            return native;

        default:
            return native;
    }
}

void CeimGS_MantisAttackCompleted(CeimGSMantisActor *a,
    const RastanDcbView *before, const RastanDcbView *after)
{
    if (a && a->valid && a->tactic == CEIMGS_WING_OPPORTUNIST && before && after &&
        before->type == RAST_MANY_ARMED_BUG_TYPE && after->type == before->type &&
        before->action1 == 0u && (before->action2 == 2u || before->action2 == 6u) &&
        before->step2 == 14u && after->action1 == 2u &&
        after->action2 == (uint16_t)(before->action2 + 2u))
        a->retreat = 16u;
}
