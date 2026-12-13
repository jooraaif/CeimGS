/*
 CeimGS - Platform and torch runtime

 Native platform and torch object updates and animation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_platform_torch_runtime.h"

void Rastan_BobbingPlatformInit(RastanDcbView *p)
{
    /*
     * $5F5F:
     * type=$18, shapeSet=3, timer=$7FFF, Action1=$04.
     * The caller-specific skin wrappers then write Action2/XTRA4/XTRA5.
     */
    p->type = RAST_BOBBING_PLATFORM_TYPE;
    p->shapeSet = 3u;
    p->timer = 0x7FFFu;
    p->action1 = RAST_BOBBING_HOLD;
}

/* Motion produces both a render span and a collision eligibility flag.
 * A visible platform pose is not automatically a supporting surface;
 * the hold state's sentinel suppresses collision independently. */
static RastanBobbingPlatformFrame make_platform_frame(
    const RastanDcbView *p, uint16_t displacement,
    uint16_t renderSpan, bool collisionActive)
{
    RastanBobbingPlatformFrame f;
    f.displacement = displacement;
    f.renderSpan = renderSpan;
    f.collisionActive = collisionActive;
    f.rawCollisionTemplate = RAST_PLATFORM_COLLISION_TEMPLATE;
    f.shapeA = (RastanShapeId)p->action2;
    f.shapeB = (RastanShapeId)p->xtra4;
    f.shapeC = (RastanShapeId)p->xtra5;
    return f;
}

RastanBobbingPlatformFrame Rastan_BobbingPlatformAdvance(
    RastanDcbView *p)
{
    for (;;)
    {
        switch (p->action1)
        {
        case RAST_BOBBING_OUTWARD: {
            uint16_t candidate = (uint16_t)(p->xtra3 + p->xtra1);

            /*
             * $67E1..$6800:
             * candidate >= $40 changes to state $02 without storing
             * candidate, then tail-enters $02 in the SAME update.
             */
            if (candidate >= RAST_BOBBING_LIMIT)
            {
                p->action1 = RAST_BOBBING_INWARD;
                continue;
            }

            p->xtra3 = candidate;
            return make_platform_frame(p, candidate, 0x0030u, true);
        }

        case RAST_BOBBING_INWARD: {
            uint16_t old = p->xtra3;

            /*
             * $6800..$6822:
             * on unsigned borrow, enter hold, seed STEP1 from XTRA2,
             * then tail-enter the hold handler immediately.
             */
            if (old < p->xtra1)
            {
                p->action1 = RAST_BOBBING_HOLD;
                p->step1 = p->xtra2;
                continue;
            }

            p->xtra3 = (uint16_t)(old - p->xtra1);
            return make_platform_frame(p, p->xtra3, 0x000Cu, true);
        }

        case RAST_BOBBING_HOLD:
            /*
             * $6822 decrements first and tests signed nonnegative.
             * While holding, the renderer receives A=2 and Y=$FFFF;
             * the negative Y sentinel suppresses the $3FC1 collision call.
             */
            p->step1 = (uint16_t)(p->step1 - 1u);
            if ((int16_t)p->step1 >= 0)
                return make_platform_frame(p, 2u, 0xFFFFu, false);

            /*
             * Hold expiry:
             *   Action1=0, XTRA3=2, then jump to $67E1 in same update.
             */
            p->action1 = RAST_BOBBING_OUTWARD;
            p->xtra3 = 2u;
            continue;

        default:
            return make_platform_frame(p, p->xtra3, 0u, false);
        }
    }
}

RastanTorchPairFrame Rastan_TorchPairAdvance(
    RastanDcbView *t)
{
    const uint16_t oldPhase = t->step1;
    RastanTorchPairFrame f;

    /*
     * $431E draws point 1 using old STEP1>>1, then $4334 captures old STEP1
     * into Y, increments stored STEP1 and wraps after old phase 5. The second
     * draw still uses that captured OLD phase. Both points are synchronized.
     */
    f.x1 = (int16_t)t->xtra1;
    f.x2 = (int16_t)t->xtra2;
    f.y = t->y;
    f.phase = oldPhase;
    f.shape = (RastanShapeId)(t->xtra3 + (oldPhase >> 1));

    t->step1 = (uint16_t)(oldPhase + 1u);
    if (oldPhase >= 5u)
        t->step1 = 0u;

    return f;
}
