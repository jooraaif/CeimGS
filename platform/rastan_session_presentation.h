/*
 CeimGS - Session presentation interface

 Host presentation entry point for session frame execution and routing.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SESSION_PRESENTATION_H
#define RASTAN_SESSION_PRESENTATION_H
#include "rastan_session_supervisor.h"
#include "rastan_pipeline_presentation.h"

/* Optional host-only observation + presentation; existing entrypoints unchanged. */
uint16_t Rastan_SessionRunFrameAndRoutePresented(
    RastanSessionState *state,
    const RastanSessionHooks *hooks,
    const RastanPipelinePresentation *presentation,
    RastanSessionFrameReport *frameReportOut);
#endif
