/*
 CeimGS - Actor view event gating

 Reconstruct visibility-dependent event admission for resident objects.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcb_view_event_gate.h"

static bool axis_allowed(uint16_t position, uint16_t view, uint16_t span)
{
    uint16_t biased = (uint16_t)(position + RAST_DCB_VIEW_EVENT_BIAS);
    uint16_t reduced;

    /* CMP view / BCC reject. */
    if (biased < view)
        return false;

    /* SBC #span with Carry set by the accepted CMP. */
    reduced = (uint16_t)(biased - span);

    /* SBC borrow branches directly to the next axis / accepted tail. */
    if (biased < span)
        return true;

    /* CMP view / BCS reject. */
    return reduced < view;
}

bool Rastan_DcbViewEventAllowed(
    int16_t dcbX,
    int16_t dcbY,
    uint16_t viewX,
    uint16_t viewY)
{
    return axis_allowed((uint16_t)dcbX, viewX, RAST_DCB_VIEW_EVENT_WIDTH)
        && axis_allowed((uint16_t)dcbY, viewY, RAST_DCB_VIEW_EVENT_HEIGHT);
}

bool Rastan_DcbViewEventAllowedView(
    const RastanDcbView *dcb,
    uint16_t viewX,
    uint16_t viewY)
{
    if (dcb == 0)
        return false;
    return Rastan_DcbViewEventAllowed(dcb->x, dcb->y, viewX, viewY);
}

static bool allowed(
    const RastanDcbView *view,
    const RastanDcbViewEventServices *services)
{
    return services != 0
        && Rastan_DcbViewEventAllowedView(
            view, services->viewX, services->viewY);
}

static bool emit(
    RastanDcbIndex dcb,
    RastanDcbViewEventSfxFn fn,
    void *user,
    uint16_t a,
    uint16_t x,
    uint16_t y)
{
    if (fn == 0)
        return false;
    fn(dcb, a, x, y, user);
    return true;
}

bool Rastan_DcbViewEventEmitRock(
    RastanDcbIndex dcb,
    const RastanDcbView *view,
    const RastanDcbViewEventServices *services)
{
    if (!allowed(view, services))
        return false;
    return emit(dcb, services->sampledSfx, services->sampledSfxUser,
                RAST_VIEW_EVENT_ROCK_A,
                RAST_VIEW_EVENT_ROCK_X,
                RAST_VIEW_EVENT_ROCK_Y);
}

bool Rastan_DcbViewEventEmitIcicle(
    RastanDcbIndex dcb,
    const RastanDcbView *view,
    const RastanDcbViewEventServices *services)
{
    if (!allowed(view, services))
        return false;
    return emit(dcb, services->waveSfx, services->waveSfxUser,
                RAST_VIEW_EVENT_ICICLE_A,
                RAST_VIEW_EVENT_ICICLE_X,
                RAST_VIEW_EVENT_ICICLE_Y);
}

bool Rastan_DcbViewEventEmitImpact(
    RastanDcbIndex dcb,
    const RastanDcbView *view,
    const RastanDcbViewEventServices *services)
{
    if (!allowed(view, services))
        return false;
    return emit(dcb, services->waveSfx, services->waveSfxUser,
                RAST_VIEW_EVENT_IMPACT_A,
                RAST_VIEW_EVENT_IMPACT_X,
                RAST_VIEW_EVENT_IMPACT_Y);
}

bool Rastan_DcbViewEventEmitPest8(
    RastanDcbIndex dcb,
    const RastanDcbView *view,
    const RastanDcbViewEventServices *services)
{
    if (!allowed(view, services) || (services->rawDp44 & 0x0004u) == 0u)
        return false;
    return emit(dcb, services->sampledSfx, services->sampledSfxUser,
                RAST_VIEW_EVENT_PEST8_A,
                RAST_VIEW_EVENT_PEST8_X,
                RAST_VIEW_EVENT_PEST8_Y);
}

bool Rastan_DcbViewEventEmitPest0(
    RastanDcbIndex dcb,
    const RastanDcbView *view,
    const RastanDcbViewEventServices *services)
{
    if (!allowed(view, services))
        return false;
    return emit(dcb, services->sampledSfx, services->sampledSfxUser,
                RAST_VIEW_EVENT_PEST0_A,
                RAST_VIEW_EVENT_PEST0_X,
                RAST_VIEW_EVENT_PEST0_Y);
}
