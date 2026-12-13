/*
 CeimGS - Player pipeline presentation interface

 Viewport binding, host publication status and presented frame entry point.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PIPELINE_PRESENTATION_H
#define RASTAN_PIPELINE_PRESENTATION_H

#include "rastan_player_pipeline.h"
#include "rastan_visible_viewport.h"

/* Production host viewport binding; original player-frame ordering is unchanged. */
typedef struct RastanPipelinePresentation
{
    RastanVisibleViewportState viewport;
} RastanPipelinePresentation;

/* The original enum's values 0..8 remain untouched in the legacy header. */
#define RASTAN_PLAYER_PIPELINE_PRESENTATION_UNAVAILABLE \
    ((RastanPlayerPipelineResult)9)
#define RASTAN_PLAYER_PIPELINE_PUBLICATION_FAILED \
    ((RastanPlayerPipelineResult)10)
#define RASTAN_PLAYER_PIPELINE_PUBLICATION_AND_RESTORE_FAILED \
    ((RastanPlayerPipelineResult)11)

/* Required presentation path; NULL/invalid presentation fails before movement. */
RastanPlayerPipelineResult Rastan_PlayerPipelineRunPresented(
    RastanPlayerPipelineState *state,
    const RastanPlayerPipelineServices *services,
    const RastanPipelinePresentation *presentation);

#endif
