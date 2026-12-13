/*
 CeimGS - Segmented spear runtime

 Reconstruct native spear extension and object state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_segmented_spear_runtime.h"

static RastanExtensionFrame make_frame(
    const RastanDcbView *v, uint16_t extension)
{
    RastanExtensionFrame f;
    f.extension = extension;
    f.action1 = v->action1;
    f.secondaryHitboxPointer = RAST_DISABLED_SECONDARY_HITBOX;
    f.directDamage = false;
    return f;
}

RastanExtensionFrame Rastan_DownwardSegmentedAdvance(
    RastanDcbView *v)
{
    for (;;)
    {
        switch (v->action1)
        {
        case RAST_EXTENSION_OUT: {
            uint16_t candidate = (uint16_t)(v->xtra3 + v->xtra1);

            /*
             * $6C1D: when candidate reaches/exceeds $40, shipping does not
             * store it. It switches to state $02 and tail-enters that state
             * in the same update.
             */
            if (candidate >= RAST_DOWNWARD_LIMIT)
            {
                v->action1 = RAST_EXTENSION_IN;
                continue;
            }

            v->xtra3 = candidate;
            return make_frame(v, candidate);
        }

        case RAST_EXTENSION_IN: {
            uint16_t old = v->xtra3;

            if (old < v->xtra1)
            {
                /*
                 * $6C46..$6C52: enter hold, load STEP1=XTRA2 and immediately
                 * execute the hold handler.
                 */
                v->action1 = RAST_EXTENSION_HOLD;
                v->step1 = v->xtra2;
                continue;
            }

            v->xtra3 = (uint16_t)(old - v->xtra1);
            return make_frame(v, v->xtra3);
        }

        case RAST_EXTENSION_HOLD:
            /*
             * $6C5E decrements first. Nonnegative values render the fixed
             * minimum extension 2. When it becomes negative, shipping resets
             * Action1, seeds XTRA3=2 and tail-enters the outward state.
             */
            v->step1 = (uint16_t)(v->step1 - 1u);
            if ((int16_t)v->step1 >= 0)
                return make_frame(v, 2u);

            v->action1 = RAST_EXTENSION_OUT;
            v->xtra3 = 2u;
            continue;

        default:
            return make_frame(v, v->xtra3);
        }
    }
}

RastanExtensionFrame Rastan_SpearAdvance(
    RastanDcbView *v)
{
    for (;;)
    {
        switch (v->action1)
        {
        case RAST_EXTENSION_OUT: {
            uint16_t candidate = (uint16_t)(v->xtra3 + v->xtra1);

            /*
             * All three spear handlers use this exact threshold behavior:
             * reaching $20 changes to retract without storing the candidate,
             * then retract logic executes immediately.
             */
            if (candidate >= RAST_SPEAR_LIMIT)
            {
                v->action1 = RAST_EXTENSION_IN;
                continue;
            }

            v->xtra3 = candidate;
            return make_frame(v, candidate);
        }

        case RAST_EXTENSION_IN: {
            uint16_t old = v->xtra3;

            if (old < v->xtra1)
            {
                v->action1 = RAST_EXTENSION_HOLD;
                v->step1 = v->xtra2;
                continue;
            }

            v->xtra3 = (uint16_t)(old - v->xtra1);
            return make_frame(v, v->xtra3);
        }

        case RAST_EXTENSION_HOLD:
            v->step1 = (uint16_t)(v->step1 - 1u);
            if ((int16_t)v->step1 >= 0)
                return make_frame(v, 0u);

            /*
             * Delay expiration resets extension to zero and immediately
             * tail-enters the outward state in the same update.
             */
            v->action1 = RAST_EXTENSION_OUT;
            v->xtra3 = 0;
            continue;

        default:
            return make_frame(v, v->xtra3);
        }
    }
}

RastanSpearRenderInfo Rastan_SpearRenderInfoFor(
    RastanSpearKind kind,
    uint16_t effectiveExtension)
{
    RastanSpearRenderInfo r;
    r.extendsRight = false;
    r.tipShape = 0;
    r.shaftShape = 0;
    r.baseShape = 0;
    r.shaftSpacing = 8;
    r.effectiveExtension = effectiveExtension;
    r.secondaryHitboxPointer = RAST_DISABLED_SECONDARY_HITBOX;

    switch (kind)
    {
    case RAST_SPEAR_R2_LEFT:
        r.tipShape = 0x0C0E;
        r.shaftShape = 0x0C0F;
        r.baseShape = 0x0C10;
        break;

    case RAST_SPEAR_R2_RIGHT:
        /*
         * $6EA4 uses $8C0E for the mirrored tip; repeated shaft/base IDs
         * remain in the same resource family.
         */
        r.extendsRight = true;
        r.tipShape = 0x8C0E;
        r.shaftShape = 0x0C0F;
        r.baseShape = 0x0C10;
        break;

    case RAST_SPEAR_R3_LEFT:
        r.tipShape = 0x1204;
        r.shaftShape = 0x1205;
        r.baseShape = 0x1206;
        break;
    }

    return r;
}
