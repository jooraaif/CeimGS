/*
 CeimGS - Impact effect runtime

 Reconstruct the state and animation of impact effects.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_impact_runtime.h"

static const RastanShapeId kImpactShapes[3] = {0x0069, 0x006A, 0x006B};

RastanImpactFrame Rastan_ImpactAdvance(RastanDcbView *v)
{
    RastanImpactFrame out = {false, false, 0, false};
    uint16_t old;

    if (v == 0 || v->type != 0x24u)
        return out;

    old = v->step1;
    out.firstFrameSetup = (old == 0u);

    /* Shipping increments STEP1 twice before the old-value CPY #6 test. */
    v->step1 = (uint16_t)(old + 2u);

    if (old >= 6u)
    {
        v->type = 0xFFFFu;
        out.freeNow = true;
        return out;
    }

    out.draw = true;
    out.shape = kImpactShapes[(old >> 1) & 3u];
    return out;
}
