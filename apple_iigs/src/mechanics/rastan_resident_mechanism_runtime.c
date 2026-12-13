/*
 CeimGS - Resident mechanism runtime

 Reconstruct native environmental mechanism state updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_resident_mechanism_runtime.h"

static const uint16_t kPulsingFlameTargets[16] = {
    0x0030, 0x0050, 0x0030, 0x0050,
    0x0030, 0x0050, 0x0090, 0x0090,
    0x0030, 0x0050, 0x0030, 0x0050,
    0x0030, 0x0050, 0x0090, 0x0090
};

static const int16_t kPulsingFlamePulse[8] = {
     8,  4,  2,  0,  0, -2, -4, -8
};

size_t Rastan_SegmentedFireAdvance(
    RastanDcbView *visual,
    RastanDrawPose *poses,
    size_t capacity)
{
    const uint16_t oldStep = visual->step1;
    const uint16_t phase = (oldStep >> 1) & 3u;
    const uint16_t count = visual->action1;
    size_t written = 0;

    /*
     * $6A79..$6A82:
     *   old STEP1 is retained in Y for this draw;
     *   stored STEP1 becomes (old+2)&7.
     */
    visual->step1 = (uint16_t)((oldStep + 2u) & 7u);

    /*
     * $6AD1 selects one of four pointers into the repeated:
     *     0,1,2,3,0,1,2,3...
     * table.  The draw loop increments X by $10 each segment.
     * Therefore segment i uses (phase+i)&3 at X+16*i.
     */
    for (uint16_t i = 0; i < count; ++i)
    {
        if (written < capacity && poses != 0)
        {
            poses[written].x = (int16_t)(visual->x + (int16_t)(16u * i));
            poses[written].y = visual->y;
            poses[written].shape =
                (RastanShapeId)(visual->xtra1 + ((phase + i) & 3u));
            ++written;
        }
    }

    return written;
}

RastanSlidingWallPose Rastan_SlidingWallAdvance(
    RastanDcbView *wall)
{
    uint16_t displacement;

    switch (wall->action1)
    {
    case 0x00:
        /*
         * $6B0D: increment first, then compare with 50.
         * Transition to $02 occurs on the update that reaches 50.
         * No wall movement occurs in this wait state.
         */
        wall->step1 = (uint16_t)(wall->step1 + 1u);
        if (wall->step1 >= 0x0032u)
        {
            wall->action1 = 0x0002u;
            wall->step1 = 0;
        }
        displacement = 0;
        break;

    case 0x02:
        /*
         * $6B2B: when old STEP1 is already 32, change to $04 and render
         * at displacement 32. Otherwise increment and use the new value.
         */
        if (wall->step1 >= 0x0020u)
        {
            wall->action1 = 0x0004u;
            displacement = 0x0020u;
        }
        else
        {
            wall->step1 = (uint16_t)(wall->step1 + 1u);
            displacement = wall->step1;
        }
        break;

    case 0x04:
        /* $6B53: terminal/open position, permanently rendered at +32. */
        displacement = 0x0020u;
        break;

    default:
        displacement = wall->step1;
        break;
    }

    RastanSlidingWallPose pose;
    pose.drawX = (int16_t)(wall->x + (int16_t)displacement);
    pose.drawY = wall->y;
    pose.collisionX = pose.drawX;
    pose.collisionY = (int16_t)(wall->y - 0x20);
    pose.copies = 6;
    pose.spacing = 16;
    pose.shape = 0x050A;
    pose.secondaryHitboxPointer = RAST_DISABLED_SECONDARY_HITBOX;
    return pose;
}

uint16_t Rastan_PulsingFlameTarget(uint16_t rngWord)
{
    return kPulsingFlameTargets[(rngWord & 0x001Eu) >> 1];
}

static uint16_t flame_action_grow(RastanDcbView *flame, uint16_t rngWord)
{
    if (flame->step1 == 0u)
        flame->xtra2 = Rastan_PulsingFlameTarget(rngWord);

    {
        uint16_t next = (uint16_t)(flame->step1 + 0x0010u);
        if (next < flame->xtra2)
        {
            flame->step1 = next;
            return next;
        }
    }

    /*
     * $708F..$7099: enter pulse state, clear XTRA3, and tail-enter the
     * pulse handler in the SAME update. STEP1 itself is not raised here.
     */
    flame->action1 = 0x0002u;
    /* $7099 tail-enters $7048, including its two INC XTRA3 writes. */
    flame->xtra3 = 2u;
    return (uint16_t)((int16_t)flame->step1 + kPulsingFlamePulse[0]);
}

static uint16_t flame_action_pulse(RastanDcbView *flame)
{
    uint16_t oldPhase = flame->xtra3;
    uint16_t i = oldPhase >> 1;

    flame->xtra3 = (uint16_t)(oldPhase + 2u);
    if (oldPhase >= 0x000Eu)
        flame->action1 = 0x0004u;

    if (i > 7u)
        i = 7u;
    return (uint16_t)((int16_t)flame->step1 + kPulsingFlamePulse[i]);
}

static uint16_t flame_action_shrink(RastanDcbView *flame, uint16_t rngWord)
{
    if (flame->step1 == 0u)
    {
        /*
         * $709B -> $7067 -> $706D: reset Action1 and immediately execute
         * the grow/new-target path in this same update.
         */
        flame->action1 = 0;
        return flame_action_grow(flame, rngWord);
    }

    flame->step1 = (uint16_t)(flame->step1 - 0x0010u);
    return flame->step1;
}

RastanPulsingFlamePose Rastan_PulsingFlameAdvance(
    RastanDcbView *flame,
    uint16_t rngWord)
{
    uint16_t effectiveExtent;
    uint16_t oldAnim;

    switch (flame->action1)
    {
    case 0x00:
        effectiveExtent = flame_action_grow(flame, rngWord);
        break;
    case 0x02:
        effectiveExtent = flame_action_pulse(flame);
        break;
    case 0x04:
        effectiveExtent = flame_action_shrink(flame, rngWord);
        break;
    default:
        effectiveExtent = flame->step1;
        break;
    }

    /* $70A5 stores EVERY path's extent, including each peak offset. The
     * wobble stream accumulates +8,+4,+2,0,0,-2,-4,-8 before retraction. */
    flame->step1 = effectiveExtent;

    /*
     * $70BA..$70C9: use OLD STEP2 as shape offset, then advance:
     * 0 -> 1 -> 2 -> 0.
     */
    oldAnim = flame->step2;
    flame->step2 = (uint16_t)(oldAnim + 1u);
    if (oldAnim == 2u)
        flame->step2 = 0;

    RastanPulsingFlamePose pose;
    pose.x = flame->x;
    pose.y = (int16_t)(flame->y - (int16_t)effectiveExtent);
    pose.shape = (RastanShapeId)(flame->xtra1 + oldAnim);
    pose.effectiveExtent = effectiveExtent;
    pose.secondaryHitboxPointer = RAST_DISABLED_SECONDARY_HITBOX;
    pose.damage = RAST_PULSING_FLAME_DAMAGE;
    return pose;
}
