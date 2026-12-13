/*
 CeimGS - Enhanced Winged Man behavior

 Alternative enemy personalities and tactical decisions.
 Shared personality allocation and wing animation for pursuit flyers.
 The lowbias32 hash in tactical_mix is by Chris Wellons (Unlicense).
 See LEGAL.md for copyright and licensing information.
*/

#include "winged_man.h"

uint16_t CeimGS_WingedManWingSelector(CeimGSGameplayMode mode, uint16_t attack,
    uint16_t frame, uint16_t dcb)
{
    /* Original attacks already animate the wings. Preserve their exact cues,
     * including the secondary-lethal render tail. Only normal flight differs. */
    if (mode != CEIMGS_GAMEPLAY_ENHANCED || attack != 0u)
        return attack;

    /* Hold the two extreme poses for an extra update: 2.5 cycles/s at
     * native 20 Hz. This is a visual tuning experiment, not frame blending. */
    static const uint16_t flap[] = {0u, 0u, 2u, 4u, 6u, 6u, 4u, 2u};
    return flap[((uint32_t)frame + (uint32_t)dcb / 2u) % 8u];
}

/* Unsigned avalanche hash: random-access tactical windows, independent of
 * the retail $D107 stream and of allocation/free order. */
static uint32_t tactical_mix(uint32_t x)
{
    x ^= x >> 16u;
    x *= UINT32_C(0x7FEB352D);
    x ^= x >> 15u;
    x *= UINT32_C(0x846CA68B);

    return x ^ (x >> 16u);
}

uint32_t CeimGS_WingedManSeed(uint16_t mmss, uint16_t yyhh, uint16_t mmdd, uint16_t weekday)
{
    return tactical_mix(((uint32_t)mmss << 16u) | yyhh) ^
        tactical_mix(((uint32_t)mmdd << 16u) | weekday);
}

CeimGSWingedManPlan CeimGS_WingedManPlanForFrame(uint32_t seed, uint16_t frame, RastanDcbIndex dcb)
{
    const uint32_t slot = (uint32_t)dcb / 2u;
    const uint32_t time = (uint32_t)frame + slot * 13u;
    CeimGSWingedManPlan plan;

    plan.tick = (unsigned)(time % 80u);
    plan.tactic = (CeimGSWingedManTactic)(tactical_mix(seed ^
        (slot * UINT32_C(0x9E3779B9)) ^ ((time / 80u) * UINT32_C(0x85EBCA6B))) %
        (uint32_t)CEIMGS_WING_TACTIC_COUNT);

    return plan;
}

static int32_t clamp32(int32_t value, int32_t low, int32_t high)
{
    if (value < low)
        return low;

    if (value > high)
        return high;

    return value;
}

void CeimGS_EnemyPersonalityObserve(CeimGSWingedManActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer, RastanDcbType type)
{
    if (!actors || (dcb & 1u) != 0u || dcb / 2u >= CEIMGS_WING_ACTOR_SLOTS)
        return;

    CeimGSWingedManActor *a = &actors[dcb / 2u];
    unsigned usage[CEIMGS_WING_TACTIC_COUNT] = {0};
    unsigned candidates[CEIMGS_WING_TACTIC_COUNT], count = 0u;
    unsigned least = CEIMGS_WING_ACTOR_SLOTS;
    const unsigned limit = Rastan_DcbHighWaterCount();
    const bool continuing = a->valid && frame == (uint16_t)(a->frame + 1u) &&
        timer == (uint16_t)(a->timer - 1u);

    /* The native scan visits high slots first and ticks each timer just
     * before dispatch. Assigned peers can therefore have the current or
     * previous frame stamp; either must still have its last observed timer.
     * Free/effect slots and unobserved newcomers do not reserve a persona. */
    for (unsigned slot = 1u; slot < limit && slot < CEIMGS_WING_ACTOR_SLOTS; ++slot)
    {
        const CeimGSWingedManActor *peer = &actors[slot];

        if (slot == dcb / 2u || !peer->valid ||
            (unsigned)peer->tactic >= CEIMGS_WING_TACTIC_COUNT ||
            (peer->frame != frame && peer->frame != (uint16_t)(frame - 1u)))
            continue;

        const RastanDcbView live = Rastan_DcbRead((RastanDcbIndex)(slot * 2u));
        if (live.type == type && live.life != 0u &&
            live.timer == peer->timer)
            ++usage[peer->tactic];
    }

    for (unsigned i = 0u; i < CEIMGS_WING_TACTIC_COUNT; ++i)
    {
        if (usage[i] < least)
        {
            least = usage[i];
            count = 0u;
        }

        if (usage[i] == least)
            candidates[count++] = i;
    }

    /* For at most five live actors all assignments are unique. With more
     * than five, balance the unavoidable duplicates. If the group shrinks,
     * repair only a duplicated persona when an unused one becomes available.
     * Native attack/movement state is never changed by allocation. */
    const bool repair = continuing && (unsigned)a->tactic < CEIMGS_WING_TACTIC_COUNT &&
        usage[a->tactic] != 0u && least == 0u;

    if (!continuing || repair)
    {
        const uint32_t choice = tactical_mix(seed ^ ((uint32_t)dcb * UINT32_C(0x9E3779B9)) ^
            ((uint32_t)frame * UINT32_C(0x85EBCA6B)));
        const unsigned entered = repair ? a->enteredView : 0u;

        *a = (CeimGSWingedManActor){0};
        a->valid = 1u;
        a->enteredView = entered;
        a->tactic = (CeimGSWingedManTactic)candidates[choice % count];
    }
    else if (a->age < 65535u)
        ++a->age;

    a->frame = frame;
    a->timer = timer;
}

void CeimGS_WingedManObserve(CeimGSWingedManActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer)
{
    CeimGS_EnemyPersonalityObserve(actors, seed, frame, dcb, timer, RAST_WINGED_MAN_TYPE);
}

void CeimGS_HarpieObserve(CeimGSWingedManActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer)
{
    if (!actors || dcb == 0u || (dcb & 1u) != 0u || dcb / 2u >= CEIMGS_WING_ACTOR_SLOTS)
        return;

    if (timer == 0xFFFFu)
        actors[dcb / 2u].valid = 0u;

    CeimGS_EnemyPersonalityObserve(actors, seed ^ UINT32_C(0xB6F89431),
        frame, dcb, timer, RAST_BAT_TYPE);
}

/* Gate new sword swings only: use the real body rectangle and the reach
 * of the active native sword pose, with a small wind-up allowance. */
bool CeimGS_WingedManAllowAttack(const CeimGSWingedManActor *a,
    const RastanDcbView *flyer, const RastanDcbView *player)
{
    if (!a || !flyer || !player || !player->life || player->action1 == 0x18u || a->retreat)
        return false;

    const int32_t x = (uint16_t)flyer->x, y = (uint16_t)flyer->y;
    const int32_t dx = (int32_t)(uint16_t)player->x - x;
    const RastanRect16 body = Rastan_PlayerBodyRect(player->action1,
        (uint16_t)player->x, (uint16_t)player->y);

    return dx >= -22 && dx <= 22 && (int32_t)body.top < y + 24 &&
        (int32_t)body.bottom >= y - 4;
}

bool CeimGS_WingedManAdmitAttack(CeimGSWingedManActor *a,
    const RastanDcbView *flyer, const RastanDcbView *player)
{
    if (!CeimGS_WingedManAllowAttack(a, flyer, player))
        return false;

    /* Count actual reachable approaches at the native admission boundary,
     * including the update on which movement first brings the enemy close. */
    if (a->tactic == CEIMGS_WING_AMBUSHER || a->tactic == CEIMGS_WING_OPPORTUNIST)
    {
        ++a->approaches;

        if ((a->tactic == CEIMGS_WING_AMBUSHER && a->approaches % 2u == 1u) ||
            (a->tactic == CEIMGS_WING_OPPORTUNIST && a->approaches % 3u != 0u))
        {
            a->retreat = 16u;
            return false;
        }
    }

    return true;
}

int16_t CeimGS_WingedManSteer(CeimGSWingedManActor *a, RastanDcbView *flyer,
    const RastanDcbView *player, uint16_t cameraX, uint16_t cameraY, int16_t playerDx)
{
    const int16_t nativeY = player != 0 ? player->y : 0;
    int32_t dx, dist, localX, localY, targetY;
    int direction, toward;
    unsigned firstVisible;

    if (!a || !flyer || !player ||
        (flyer->type != RAST_WINGED_MAN_TYPE && flyer->type != RAST_BAT_TYPE) ||
        player->life == 0u || player->action1 == 0x18u ||
        flyer->action2 != RAST_PURSUIT_FLYER_ACTION2_PROXIMITY ||
        (flyer->action1 != RAST_FLYING_FAST_PURSUIT &&
         flyer->action1 != RAST_FLYING_FINE_PURSUIT))
        return nativeY;

    dx = (int32_t)(uint16_t)player->x - (uint16_t)flyer->x;
    dist = dx < 0 ? -dx : dx;
    localX = (uint16_t)flyer->x - (int32_t)cameraX;
    localY = (uint16_t)flyer->y - (int32_t)cameraY;

    if (localX < -15 || localX > 143 || localY < 12 || localY > 160)
        return nativeY;

    firstVisible = !a->enteredView;
    a->enteredView = 1u;
    toward = dx < 0 ? -2 : 2;
    direction = toward;
    targetY = (uint16_t)nativeY;

    /* Native Pursuer: no additional steering. Impatient joins the native
     * fast state only when the player is actually moving away. */
    if (a->tactic == CEIMGS_WING_PURSUER)
        return (int16_t)(uint16_t)clamp32(targetY + (dist <= 32 && localY < 136 ? 48 : 0), 0, 65535);

    if (a->tactic == CEIMGS_WING_IMPATIENT)
    {
        if (dist >= 48 && ((dx > 0 && playerDx > 0) || (dx < 0 && playerDx < 0)))
        {
            if (flyer->action1 == RAST_FLYING_FINE_PURSUIT)
            {
                flyer->action1 = RAST_FLYING_FAST_PURSUIT;
                flyer->xtra2 = 0u;
            }
        }
        else
            return (int16_t)(uint16_t)clamp32(targetY + (dist <= 32 && localY < 136 ? 48 : 0), 0, 65535);
    }
    else if (a->tactic == CEIMGS_WING_INTERCEPTOR)
    {
        /* Immediate charge on the first visible dispatch; native fast
         * counter controls its duration. Later flight is ordinary pursuit. */
        if (firstVisible && flyer->action1 == RAST_FLYING_FINE_PURSUIT && dist >= 28)
        {
            flyer->action1 = RAST_FLYING_FAST_PURSUIT;
            flyer->xtra2 = 0u;
        }
        else if (dist <= 28)
            return (int16_t)(uint16_t)clamp32(targetY + (localY < 136 ? 48 : 0), 0, 65535);
    }
    else if (a->tactic == CEIMGS_WING_AMBUSHER || a->tactic == CEIMGS_WING_OPPORTUNIST)
    {
        /* The admission callback owns the approach count and feint decision. */
        if (a->retreat)
        {
            direction = -toward;
            --a->retreat;

            if (localY > 32)
                targetY -= 16;
        }
        else if (a->tactic == CEIMGS_WING_AMBUSHER && dist >= 32 && localY > 32 &&
                 (a->age % 80u) < 28u)
        {
            /* Rise on the approach, then descend into sword range. */
            targetY -= 24;

            if (flyer->action1 == RAST_FLYING_FAST_PURSUIT)
            {
                flyer->action1 = RAST_FLYING_FINE_PURSUIT;
                flyer->xtra2 = 0u;
            }
        }
        else if (localY < 136)
        {
            /* Fine flight normally seeks a line 60 above the player.
             * Bias down to let actual sword reach become possible. */
            targetY += 48;
        }
    }
    else
        return nativeY;

    if (direction != toward &&
        ((direction < 0 && localX <= 24) || (direction > 0 && localX >= 120)))
        direction = toward;

    flyer->xtra1 = (uint16_t)(int16_t)direction;
    flyer->face = direction > 0 ? 0x8000u : 0u;

    /* Attack feasibility still uses the real player rectangle. */
    if (!a->retreat && dist <= 28 && localY < 136 &&
        a->tactic != CEIMGS_WING_PURSUER)
        targetY += targetY == (uint16_t)nativeY ? 48 : 0;

    return (int16_t)(uint16_t)clamp32(targetY, 0, 65535);
}
