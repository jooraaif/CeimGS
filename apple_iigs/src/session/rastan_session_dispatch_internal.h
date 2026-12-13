/*
 CeimGS - Internal session dispatch

 Private session dispatch interfaces for reconstructed and host frame execution.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SESSION_DISPATCH_INTERNAL_H
#define RASTAN_SESSION_DISPATCH_INTERNAL_H
#include "rastan_session_supervisor.h"
typedef RastanPlayerPipelineResult (*RastanSessionPipelineInvoke)(
    RastanPlayerPipelineState *state,
    const RastanPlayerPipelineServices *services,
    void *context);
uint16_t Rastan_SessionRunFrameAndRouteInternal(
    RastanSessionState *state,
    const RastanSessionHooks *hooks,
    RastanSessionFrameReport *frameReportOut,
    RastanSessionPipelineInvoke invoke,
    void *invokeContext);
#endif
