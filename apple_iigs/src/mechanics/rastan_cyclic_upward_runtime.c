/*
 CeimGS - Cyclic upward mechanisms

 Reconstruct the native recurring upward motion and object state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_cyclic_upward_runtime.h"

static RastanCyclicBarrierFrame barrier_frame(
    uint16_t extent, bool eventTriggered)
{
    RastanCyclicBarrierFrame f;
    f.renderExtent = extent;
    f.eventTriggered = eventTriggered;
    f.eventValue = eventTriggered ? RAST_CYCLIC_EVENT_VALUE : 0u;
    f.secondaryHitboxPointer = RAST_DISABLED_SECONDARY_HITBOX;
    return f;
}

RastanCyclicBarrierFrame Rastan_CyclicBarrierAdvance(
    RastanDcbView *v)
{
    for (;;)
    {
        switch (v->action1)
        {
        case 0x00: {
            uint16_t old = v->step1;
            v->step1 = (uint16_t)(v->step1 + 1u);

            /*
             * $6908 compares A loaded BEFORE INC memory.
             * Old values below $14 render extent zero.
             */
            if (old < 0x0014u)
                return barrier_frame(0u, false);

            v->action1 = 0x0002u;
            v->step1 = 0u;
            return barrier_frame(0u, false);
        }

        case 0x02: {
            uint16_t old = v->step1;
            uint16_t stored = (uint16_t)(old + 4u);
            uint16_t render = (uint16_t)(stored - 3u);
            v->step1 = stored;

            if (render < 0x0058u)
                return barrier_frame(render, false);

            /*
             * $693A..$6952: enter $04, clear STEP1, fire $11AC event,
             * then fall directly into state-$04 logic in the same update.
             */
            v->action1 = 0x0004u;
            v->step1 = 0u;

            {
                uint16_t oldHold = v->step1;
                v->step1 = (uint16_t)(v->step1 + 1u);
                (void)oldHold;
            }
            return barrier_frame(0x0056u, true);
        }

        case 0x04: {
            uint16_t old = v->step1;
            v->step1 = (uint16_t)(v->step1 + 1u);

            if (old < 0x005Au)
                return barrier_frame(0x0056u, false);

            /*
             * $6964 seeds STEP1=$54 and immediately enters retract state.
             * Retract stores $52 but renders old accumulator $54 this frame.
             */
            v->action1 = 0x0006u;
            v->step1 = 0x0054u;
            v->step1 = (uint16_t)(v->step1 - 2u);
            return barrier_frame(0x0054u, false);
        }

        case 0x06: {
            uint16_t old = v->step1;
            v->step1 = (uint16_t)(v->step1 - 2u);

            if ((int16_t)v->step1 >= 0)
                return barrier_frame(old, false);

            /*
             * Underflow resets and tail-enters state $00 in the same update.
             */
            v->action1 = 0u;
            v->step1 = 0u;
            continue;
        }

        default:
            return barrier_frame(v->step1, false);
        }
    }
}

static RastanUpwardSegmentedFrame upward_frame(
    uint16_t extension, bool collisionActive, uint16_t contactDamage)
{
    RastanUpwardSegmentedFrame f;
    f.extension = extension;
    f.collisionActive = collisionActive;
    f.contactDamage = contactDamage;
    f.secondaryHitboxPointer = RAST_DISABLED_SECONDARY_HITBOX;
    return f;
}

RastanUpwardSegmentedFrame Rastan_UpwardSegmentedAdvance(
    RastanDcbView *v)
{
    for (;;)
    {
        switch (v->action1)
        {
        case 0x00: {
            uint16_t candidate = (uint16_t)(v->xtra3 + v->xtra1);
            if (candidate >= 0x0040u)
            {
                v->action1 = 0x0002u;
                continue;
            }

            v->xtra3 = candidate;
            /* $7B09 LDY #$0030 -> $7B4E STY $7BE7. */
            return upward_frame(candidate, true, 0x0030u);
        }

        case 0x02: {
            uint16_t old = v->xtra3;
            if (old < v->xtra1)
            {
                v->action1 = 0x0004u;
                v->step1 = v->xtra2;
                continue;
            }

            v->xtra3 = (uint16_t)(old - v->xtra1);
            /* $7B2A LDY #$000C -> $7B4E STY $7BE7. */
            return upward_frame(v->xtra3, true, 0x000Cu);
        }

        case 0x04:
            v->step1 = (uint16_t)(v->step1 - 1u);
            if ((int16_t)v->step1 >= 0)
            {
                /*
                 * $7B42 uses extension 2 but LDY #$FFFF; $7BB7 BMI skips
                 * the $3FC1 collision call during this hold pose.
                 */
                return upward_frame(2u, false, 0u);
            }

            v->action1 = 0u;
            v->xtra3 = 2u;
            continue;

        default:
            return upward_frame(v->xtra3, true, 0u);
        }
    }
}
