/*
 CeimGS - Enhanced ground enemy behavior

 Shared tactics for Green Warrior, Sword Warrior, Skeleton, Serpent Lady and Goat Man.
 See LEGAL.md for copyright and licensing information.
*/

#include "ground_warrior.h"
#include "enemies/rastan_dcbskel_terrain.h"
#include "enemies/rastan_snake_terrain_runtime.h"
#include "enemies/rastan_resident_range.h"

enum
{
    JUMP_UNUSED = 0,
    JUMP_ATTACK_ADMITTED,
    JUMP_PENDING,
    JUMP_COOLDOWN
};

static bool ground_type(RastanDcbType type)
{
    return type == RAST_GREEN_WARRIOR_TYPE || type == RAST_SWORD_WARRIOR_TYPE ||
        type == RAST_DCBSKEL_SKELETON_TYPE || type == RAST_SNAKE_TYPE ||
        type == RAST_DCBSKEL_GOAT_MAN_TYPE;
}

static void observe_ground(CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer, RastanDcbType type)
{
    if (!actors || dcb == 0u || (dcb & 1u) != 0u || dcb / 2u >= CEIMGS_WING_ACTOR_SLOTS)
        return;

    /* Native allocation initializes TIMER=0, then dispatch decrements it.
     * Treat first dispatch/wrap conservatively as a fresh lifetime. */
    if (timer == 0xFFFFu)
        actors[dcb / 2u].valid = 0u;

    const CeimGSGroundWarriorActor previous = actors[dcb / 2u];
    CeimGS_EnemyPersonalityObserve(actors, seed ^ UINT32_C(0xB5297A4D),
        frame, dcb, timer, type);
    CeimGSGroundWarriorActor *a = &actors[dcb / 2u];

    /* A persona repair must not strand an already launched native leap.
     * Retain its motion continuation only for the same live DCB. */
    if (previous.valid && previous.cliffFlight &&
        frame == (uint16_t)(previous.frame + 1u) && timer == (uint16_t)(previous.timer - 1u))
    {
        a->cliffFlight = 1u;
        a->cliffAttackStep = previous.cliffAttackStep;
    }

    /* Count native simulation dispatches, not rendered frames or wall time.
     * Allocation/reset already clears incompatible private state. */
    if (a->postAttackJump == JUMP_COOLDOWN && a->postAttackJumpCooldown != 0u &&
        --a->postAttackJumpCooldown == 0u)
        a->postAttackJump = JUMP_UNUSED;
}

void CeimGS_GroundWarriorObserve(CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer)
{
    observe_ground(actors, seed, frame, dcb, timer, RAST_GREEN_WARRIOR_TYPE);
}

void CeimGS_SwordWarriorObserve(CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer)
{
    observe_ground(actors, seed ^ UINT32_C(0x24B7C019), frame, dcb, timer, RAST_SWORD_WARRIOR_TYPE);
}

void CeimGS_SkeletonObserve(CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer)
{
    observe_ground(actors, seed ^ UINT32_C(0x75E34AB1), frame, dcb, timer, RAST_DCBSKEL_SKELETON_TYPE);
}

void CeimGS_SerpentObserve(CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer)
{
    observe_ground(actors, seed ^ UINT32_C(0xF41C7359), frame, dcb, timer, RAST_SNAKE_TYPE);
}

void CeimGS_GoatObserve(CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS],
    uint32_t seed, uint16_t frame, RastanDcbIndex dcb, uint16_t timer)
{
    observe_ground(actors, seed ^ UINT32_C(0x9E6C42B7), frame, dcb, timer, RAST_DCBSKEL_GOAT_MAN_TYPE);
}

static bool short_attack_range(RastanDcbType type)
{
    return type == RAST_SNAKE_TYPE || type == RAST_DCBSKEL_GOAT_MAN_TYPE;
}

static bool ground_attack_in_range(const RastanDcbView *v, const RastanDcbView *player)
{
    if (short_attack_range(v->type))
        return Rastan_ModularAttackDistance(player->x, v->x) < 20u &&
               Rastan_ModularAttackDistance(player->y, v->y) < 50u;

    return Rastan_GroundWarriorAttackInRange(v, player->x, player->y);
}

static int32_t ground_delta(int16_t a, int16_t b)
{
    const int32_t d = (int32_t)(uint16_t)a - (uint16_t)b;
    return d < 0 ? -d : d;
}

void CeimGS_GroundWarriorSteer(CeimGSGroundWarriorActor *a, RastanDcbView *v,
    const RastanDcbView *player, uint16_t cameraX, int16_t playerDx)
{
    if (!a || !a->valid || !v || !player || !ground_type(v->type) ||
        !player->life || player->action1 == 0x18u)
        return;

    /* Rearm only after separation, including separation during a swing.
     * Hysteresis prevents repeated coin flips at the edge of attack range. */
    if (a->tactic == CEIMGS_WING_INTERCEPTOR &&
        (ground_delta(player->x, v->x) >= 48 || ground_delta(player->y, v->y) >= 64))
        a->earlyAttackTried = 0u;

    if (v->action1 != RAST_GROUND_WARRIOR_GROUND_MOVE || v->action2 != 0u ||
        (v->xtra1 != 2u && v->xtra1 != 0xFFFEu))
        return;

    const int32_t dx = (int32_t)(uint16_t)player->x - (uint16_t)v->x;
    const int32_t localX = (int32_t)(uint16_t)v->x - cameraX;
    const int toward = dx < 0 ? -2 : 2;
    int direction = toward;
    unsigned cadence = 8u;

    if (localX < 8 || localX > 152)
        return;

    /* Native Pursuer is the original reference personality. Never change
     * velocity magnitude, Y, action cursors or face during an active move. */
    if (a->tactic == CEIMGS_WING_PURSUER)
        return;

    if (a->retreat)
    {
        direction = -toward;

        if ((direction < 0 && localX <= 24) || (direction > 0 && localX >= 120))
        {
            a->retreat = 0u; /* do not deliberately run out of view */
            return;
        }

        /* Re-evaluate only periodically, so a native wall reversal or
         * terrain action is not overwritten on every simulation update. */
        const unsigned remaining = a->retreat--;
        if (remaining % 4u != 0u)
            return;
    }
    else
    {
        switch (a->tactic)
        {
            case CEIMGS_WING_INTERCEPTOR:
                if (dx > 26 || dx < -26)
                {
                    const int32_t motion = playerDx < -4 ? -4 : playerDx > 4 ? 4 : playerDx;
                    direction = dx + motion * 6 < 0 ? -2 : 2;
                }

                cadence = 6u;
                break;

            case CEIMGS_WING_AMBUSHER:
            case CEIMGS_WING_OPPORTUNIST:
                break;

            case CEIMGS_WING_IMPATIENT: /* ground Berserker */
                cadence = 4u;
                break;

            default:
                return;
        }

        if (a->age % cadence != 0u || (dx >= -4 && dx <= 4))
            return;
    }

    /* The original terrain probe consumes the direction on this dispatch,
     * and may reverse, step, leap or fall. Its decision is authoritative. */
    v->xtra1 = (uint16_t)(int16_t)direction;
}

bool CeimGS_GroundWarriorAdmitAttack(CeimGSGroundWarriorActor *a,
    const RastanDcbView *v, const RastanDcbView *player)
{
    if (!a || !a->valid || !v || !player || !ground_type(v->type) ||
        !player->life || player->action1 == 0x18u || a->retreat ||
        !ground_attack_in_range(v, player))
        return false;

    /* Called only on a real in-range native attack admission, not during
     * active swings. Feints leave the native ground controller running. */
    if (a->tactic == CEIMGS_WING_AMBUSHER || a->tactic == CEIMGS_WING_OPPORTUNIST)
    {
        ++a->approaches;

        if (a->tactic == CEIMGS_WING_AMBUSHER ? a->approaches % 2u != 0u : a->approaches % 3u != 0u)
        {
            a->retreat = a->tactic == CEIMGS_WING_AMBUSHER ? 8u : 12u;
            /* Goat Ambusher feints with a native backward leap when there
             * is room; ordinary walking retreat remains the fallback. */
            if (v->type == RAST_DCBSKEL_GOAT_MAN_TYPE &&
                a->tactic == CEIMGS_WING_AMBUSHER && a->postAttackJump == JUMP_UNUSED)
                a->postAttackJump = JUMP_PENDING;
            return false;
        }
    }

    if (a->tactic == CEIMGS_WING_INTERCEPTOR)
        a->earlyAttackTried = 1u;

    if (a->tactic == CEIMGS_WING_OPPORTUNIST && a->postAttackJump == JUMP_UNUSED)
        a->postAttackJump = JUMP_ATTACK_ADMITTED;

    return true;
}

bool CeimGS_GroundWarriorTryEarlyAttack(CeimGSGroundWarriorActor *a,
    const RastanDcbView *v, const RastanDcbView *player, uint32_t seed, RastanDcbIndex dcb)
{
    if (!a || !a->valid || a->tactic != CEIMGS_WING_INTERCEPTOR ||
        a->earlyAttackTried || !v || !player || !ground_type(v->type) ||
        !player->life || player->action1 == 0x18u || a->retreat ||
        v->action1 != RAST_GROUND_WARRIOR_GROUND_MOVE || v->action2 != 0u)
        return false;

    const int32_t dx = ground_delta(player->x, v->x);
    const int32_t dy = ground_delta(player->y, v->y);

    /* Serpent and Goat use the shorter native 20-unit admission threshold. */
    const int32_t near = short_attack_range(v->type) ? 20 : 26;
    const int32_t far = short_attack_range(v->type) ? 32 : 40;

    if (dx < near || dx >= far || dy >= 50)
        return false;

    /* The original ground tail already faces the player at this distance.
     * Choose once per approach, with an independent, domain-separated
     * tactical hash. A declined swing remains declined until separation. */
    a->earlyAttackTried = 1u;
    seed ^= UINT32_C(0xD6E8FEB9);

    return (CeimGS_WingedManSeed((uint16_t)seed, (uint16_t)(seed >> 16u),
        a->frame, dcb) & 1u) != 0u;
}

static bool completed_ground_attack(const RastanDcbView *v)
{
    if (v->type == RAST_GREEN_WARRIOR_TYPE)
        return v->action1 == RAST_GROUND_WARRIOR_COMBAT_OR_DRAW && v->action2 == 1u && v->step2 == 9u;

    if (v->type == RAST_SWORD_WARRIOR_TYPE)
        return v->step2 == 9u &&
            ((v->action1 == RAST_GROUND_WARRIOR_COMBAT_OR_DRAW &&
              (v->action2 == RAST_SWORD_WARRIOR_ATTACK_STANDING ||
               v->action2 == RAST_SWORD_WARRIOR_ATTACK_LOW)) ||
             (v->action1 == RAST_SWORD_WARRIOR_COMBAT_MACHINE &&
              v->action2 == RAST_SWORD_WARRIOR_ATTACK_JUMPING));

    if (v->type == RAST_SNAKE_TYPE)
        return (v->action1 == RAST_SNAKE_COMBAT_DRAW || v->action1 == RAST_SNAKE_ATTACK_CONTINUE) &&
               v->action2 == 1u && v->step2 == 8u;

    if (v->type == RAST_DCBSKEL_GOAT_MAN_TYPE)
        return v->action1 == RAST_GOAT_COMBAT_DRAW && v->action2 == 1u && v->step2 == 10u;

    if (v->type == RAST_DCBSKEL_SKELETON_TYPE)
        return (v->action1 == RAST_SKEL_COMBAT_DRAW &&
                ((v->action2 == RAST_SKEL_ATTACK_A && v->step2 == 6u) ||
                 (v->action2 == RAST_SKEL_ATTACK_LOW && v->step2 == 8u))) ||
               (v->action1 == RAST_SKEL_COMBAT_DRAW_ALIAS &&
                v->action2 == RAST_SKEL_ATTACK_JUMP && v->step2 == 9u);

    return false;
}

void CeimGS_GroundWarriorAttackCompleted(CeimGSGroundWarriorActor *a,
    const RastanDcbView *before, const RastanDcbView *after)
{
    if (!a || !a->valid || a->tactic != CEIMGS_WING_OPPORTUNIST ||
        a->postAttackJump != JUMP_ATTACK_ADMITTED || !before || !after ||
        after->type != before->type)
        return;

    if (completed_ground_attack(before) &&
        after->action1 == RAST_GROUND_WARRIOR_GROUND_MOVE && after->action2 == 0u)
        a->postAttackJump = JUMP_PENDING;
    else if (after->type == RAST_DCBSKEL_SKELETON_TYPE &&
             (after->action1 == RAST_SKEL_GROUND_SINK || after->action2 == 0u))
        a->postAttackJump = JUMP_UNUSED; /* Native chooser declined or sank. */
}

bool CeimGS_GroundWarriorTryRetreatJump(CeimGSGroundWarriorActor *a,
    RastanDcbView *v, const RastanDcbView *player, uint16_t cameraX,
    const RastanTerrainProbeOps *terrain)
{
    static const int16_t arc[9] = {0, -4, -7, -9, -10, -9, -7, -4, 0};

    if (!a || !a->valid || !v || !player || a->postAttackJump != JUMP_PENDING)
        return false;

    const bool goatFeint = v->type == RAST_DCBSKEL_GOAT_MAN_TYPE &&
        a->tactic == CEIMGS_WING_AMBUSHER && a->retreat != 0u;
    if (a->tactic != CEIMGS_WING_OPPORTUNIST && !goatFeint)
        return false;

    /* A completed swing or Goat feint earns one attempt. Even a blocked
     * route starts the cooldown so unsafe jumps cannot be retried each tick. */
    a->postAttackJump = JUMP_COOLDOWN;
    a->postAttackJumpCooldown = CEIMGS_GREEN_RETREAT_JUMP_COOLDOWN;

    if (!ground_type(v->type) || !player->life ||
        player->action1 == 0x18u || v->action1 != RAST_GROUND_WARRIOR_GROUND_MOVE ||
        v->action2 != 0u || !terrain || !terrain->surface368C ||
        !terrain->clearance36F9 || !terrain->clearance3750 ||
        (uint16_t)v->y < 32u || !ground_attack_in_range(v, player))
        return false;

    const int32_t x = (uint16_t)v->x;
    const int32_t local = x - cameraX;

    /* Equal X: choose opposite native facing; otherwise move away from player. */
    const int direction = (uint16_t)player->x > x ? -2 :
        (uint16_t)player->x < x ? 2 : ((v->face & 0x8000u) != 0u ? -2 : 2);
    const int32_t end = x + direction * 16;

    if (local < 16 || local > 144 || end < 8 || end > 65527 ||
        end - cameraX < 16 || end - cameraX > 144)
        return false;

    /* Native leap is four rise + four fall updates, each moving 2*XTRA1.
     * Require ordinary flat-ground classification along the proposed route,
     * plus native directional clearance at each raised pose. This is a
     * conservative probe gate, not a new physics or collision model. */
    RastanDcbView probe = *v;
    probe.xtra1 = (uint16_t)(int16_t)direction;

    for (unsigned i = 0u; i < 9u; ++i)
    {
        probe.x = (int16_t)(uint16_t)(x + direction * 2 * (int32_t)i);
        probe.y = v->y;

        RastanTerrainProbeSetup setup;
        if (probe.type == RAST_SNAKE_TYPE)
            setup = Rastan_SnakeTerrainProbeSetup(&probe);
        else if (probe.type == RAST_DCBSKEL_SKELETON_TYPE)
            setup = Rastan_SkeletonTerrainSetup(&probe);
        else if (probe.type == RAST_DCBSKEL_GOAT_MAN_TYPE)
            setup = Rastan_GoatTerrainSetup(&probe);
        else
            setup = Rastan_ResidentGroundProbeSetup(&probe);

        if (Rastan_ClassifyGroundA2C9(Rastan_GroundSelectorFromXtra1(probe.xtra1),
            &setup, terrain).a != RAST_GROUND_ADVANCE)
            return false;

        const RastanTerrainClearanceFn clearance = direction > 0 ?
            terrain->clearance36F9 : terrain->clearance3750;

        if (clearance(&setup, arc[i], terrain->user) == 0u)
            return false;
    }

    /* Enter the existing action through its ordinary probe-transition owner.
     * The original scheduler owns all eight displacements, collision checks,
     * native draw poses and the landing tail, including an F6 change midair. */
    v->xtra1 = probe.xtra1;
    if (v->type == RAST_DCBSKEL_GOAT_MAN_TYPE)
        Rastan_GoatApplyGroundProbe(v, RAST_GOAT_PROBE_ENTER_LEAP_RISE, 0u);
    else
        Rastan_GroundWarriorApplyProbe(v, RAST_GW_PROBE_LEAP_RISE, 0u);

    if (goatFeint)
        a->retreat = 0u; /* the leap replaces, rather than adds to, the walk retreat */

    return true;
}

/* The fearless cliff manoeuvre belongs exclusively to Green Pursuers. */
static bool cliff_personality(const CeimGSGroundWarriorActor *a, RastanDcbType type)
{
    return a && a->valid && a->tactic == CEIMGS_WING_PURSUER &&
        type == RAST_GREEN_WARRIOR_TYPE;
}

bool CeimGS_GroundWarriorTryCliffPursuit(CeimGSGroundWarriorActor *a,
    RastanDcbView *v, const RastanDcbView *player, const RastanTerrainProbeOps *terrain)
{
    if (!v || !player || !ground_type(v->type) || !cliff_personality(a, v->type) ||
        !player->life ||
        player->action1 == 0x18u || v->action1 != RAST_GROUND_WARRIOR_GROUND_MOVE ||
        v->action2 != 0u || !terrain || !terrain->surface368C ||
        !terrain->clearance36F9 || !terrain->clearance3750)
        return false;

    const int32_t dx = (int32_t)(uint16_t)player->x - (uint16_t)v->x;
    const int32_t dy = (int32_t)(uint16_t)player->y - (uint16_t)v->y;

    if (dy < 32 || dx == 0 || dx <= -100 || dx >= 100 ||
        (uint16_t)v->x < 32u || (uint16_t)v->x > 65503u)
        return false;

    const int16_t direction = dx < 0 ? -2 : 2;
    const int16_t side = direction < 0 ? -16 : 16;
    RastanDcbView probe = *v;
    probe.xtra1 = (uint16_t)direction;

    const RastanTerrainProbeSetup setup = Rastan_ResidentGroundProbeSetup(&probe);
    const RastanTerrain368CResult ahead = terrain->surface368C(&setup, 0, 0, terrain->user);
    const RastanTerrain368CResult farther = terrain->surface368C(&setup, side, 0, terrain->user);
    const RastanTerrain368CResult behind = terrain->surface368C(&setup, (int16_t)-side, 0, terrain->user);
    const RastanTerrainClearanceFn clear = direction > 0 ? terrain->clearance36F9 : terrain->clearance3750;

    /* A real ledge, not a wall, a short native gap leap, or a marked
     * water/hazard cell. No search limit for the eventual landing depth.
     * The native falling controller still owns every displacement. */
    if (ahead.carrySet || farther.carrySet || !behind.carrySet ||
        ((ahead.word | farther.word) & 0x0B00u) != 0u || !clear(&setup, 0, terrain->user))
        return false;

    v->xtra1 = probe.xtra1;
    v->face = direction > 0 ? 0x8000u : 0u;

    /* Follow the actual native rise (4 x 4 X, -10 Y), then its ordinary
     * falling-start motion (4 x 2 X, +10 Y). Check the forward clearance
     * of the entire short arc. A blocked arc retains the accepted drop. */
    static const int16_t arcY[9] = {0, -4, -7, -9, -10, -9, -7, -4, 0};
    static const int16_t arcX[9] = {0, 4, 8, 12, 16, 18, 20, 22, 24};
    bool jump = (uint16_t)v->y >= 32u;

    for (unsigned i = 0u; jump && i < 9u; ++i)
    {
        probe.x = (int16_t)((int32_t)(uint16_t)v->x + (direction < 0 ? -arcX[i] : arcX[i]));
        const RastanTerrainProbeSetup sample = Rastan_ResidentGroundProbeSetup(&probe);

        if (!clear(&sample, arcY[i], terrain->user))
            jump = false;
    }

    a->cliffFlight = 1u;
    a->cliffAttackStep = 0u;
    Rastan_GroundWarriorApplyProbe(v, jump ? RAST_GW_PROBE_LEAP_RISE : RAST_GW_PROBE_FALL_START, 0u);

    return true;
}

/* Return a one-based native sword pose, or zero for an ordinary body
 * query. Locomotion keeps its own ACTION1/STEP1 and never enters $A005. */
uint16_t CeimGS_GroundWarriorCliffAttack(CeimGSGroundWarriorActor *a,
    RastanDcbView *v, const RastanDcbView *player)
{
    if (!a || !a->valid || !a->cliffFlight ||
        !v || !player || v->type != RAST_GREEN_WARRIOR_TYPE || !player->life ||
        player->action1 == 0x18u || v->action2 != 0u ||
        (v->action1 != RAST_GROUND_WARRIOR_FALL_START &&
         v->action1 != RAST_GROUND_WARRIOR_FALL_CONTINUE) || a->cliffAttackStep >= 9u)
        return 0u;

    if (a->cliffAttackStep == 0u)
    {
        const int32_t dx = (int32_t)(uint16_t)player->x - (uint16_t)v->x;
        const int32_t dy = (int32_t)(uint16_t)player->y - (uint16_t)v->y;

        /* Begin as the target enters the falling sword's approach band.
         * Do not change reach: each native sword pose can still miss. */
        if (dx <= -26 || dx >= 26 || dy < 0 || dy >= 40)
            return 0u;

        if (dx != 0)
            v->face = dx > 0 ? 0x8000u : 0u;
    }

    return (uint16_t)++a->cliffAttackStep;
}

void CeimGS_GroundWarriorCliffFinished(CeimGSGroundWarriorActor *a, const RastanDcbView *v)
{
    if (!a || !v || !a->cliffFlight)
        return;

    if (v->action1 != RAST_GROUND_WARRIOR_LEAP_RISE &&
        v->action1 != RAST_GROUND_WARRIOR_FALL_START &&
        v->action1 != RAST_GROUND_WARRIOR_FALL_CONTINUE)
    {
        a->cliffFlight = 0u;
        a->cliffAttackStep = 0u;
    }
}

bool CeimGS_GroundWarriorReconcileCliffRise(const CeimGSGroundWarriorActor *a, RastanDcbView *v)
{
    if (!a || !a->valid || !a->cliffFlight || !v || v->type != RAST_GREEN_WARRIOR_TYPE ||
        v->action1 != RAST_GROUND_WARRIOR_LEAP_RISE)
        return false;

    /* F6 can discard the enhanced sword/flight policy at any point.
     * Continue at the current position in an ordinary native fall. */
    Rastan_GroundWarriorApplyProbe(v, RAST_GW_PROBE_FALL_START, 0u);

    return true;
}
