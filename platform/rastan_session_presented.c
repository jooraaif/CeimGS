/*
 CeimGS - Presented session dispatch

 Bind the presented player pipeline to the reconstructed session dispatcher.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_session_presentation.h"
#include "rastan_session_dispatch_internal.h"

static RastanPlayerPipelineResult run_presented_pipeline(
    RastanPlayerPipelineState *state,
    const RastanPlayerPipelineServices *services,
    void *context)
{
    return Rastan_PlayerPipelineRunPresented(
        state, services, (const RastanPipelinePresentation *)context);
}

uint16_t Rastan_SessionRunFrameAndRoutePresented(
    RastanSessionState *state,
    const RastanSessionHooks *hooks,
    const RastanPipelinePresentation *presentation,
    RastanSessionFrameReport *frameReportOut)
{
    return Rastan_SessionRunFrameAndRouteInternal(
        state, hooks, frameReportOut, run_presented_pipeline,
        (void *)presentation);
}
