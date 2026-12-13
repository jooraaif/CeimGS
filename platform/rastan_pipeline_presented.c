/*
 CeimGS - Player pipeline presentation

 Validate the host viewport and publish each frame before transient sprite restoration.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_pipeline_presentation.h"
#include "rastan_pipeline_observer_internal.h"

_Static_assert((int)RASTAN_PLAYER_PIPELINE_PRESENTATION_UNAVAILABLE ==
                   RASTAN_PIPELINE_HOST_PRESENTATION_UNAVAILABLE,
               "presentation status mismatch");
_Static_assert((int)RASTAN_PLAYER_PIPELINE_PUBLICATION_FAILED ==
                   RASTAN_PIPELINE_HOST_PUBLICATION_FAILED,
               "publication status mismatch");
_Static_assert((int)RASTAN_PLAYER_PIPELINE_PUBLICATION_AND_RESTORE_FAILED ==
                   RASTAN_PIPELINE_HOST_PUBLICATION_AND_RESTORE_FAILED,
               "publication/restore status mismatch");

static RastanPlayerPipelineResult presentation_preflight(
    const RastanPlayerPipelineServices *services, void *context)
{
    const RastanPipelinePresentation *p =
        (const RastanPipelinePresentation *)context;
    if (p == NULL || services->frameShapesState->memory == NULL ||
        services->scrollCopyState->screen != p->viewport.logicalScreen ||
        services->frameShapesState->memory->screen != p->viewport.logicalScreen ||
        services->scrollCopyState->screenSize < RASTAN_SCROLL_COPY_SCREEN_SIZE ||
        services->frameShapesState->memory->screenSize < RASTAN_SCROLL_COPY_SCREEN_SIZE ||
        Rastan_VisibleViewportValidate(&p->viewport) != RASTAN_VISIBLE_VIEWPORT_OK)
        return RASTAN_PLAYER_PIPELINE_PRESENTATION_UNAVAILABLE;
    return RASTAN_PLAYER_PIPELINE_OK;
}

static int presentation_publish(void *context)
{
    const RastanPipelinePresentation *p =
        (const RastanPipelinePresentation *)context;
    /* Publish the real viewport before the engine restores transient sprites. */
    return Rastan_VisibleViewportPublish(&p->viewport) == RASTAN_VISIBLE_VIEWPORT_OK;
}

RastanPlayerPipelineResult Rastan_PlayerPipelineRunPresented(
    RastanPlayerPipelineState *state,
    const RastanPlayerPipelineServices *services,
    const RastanPipelinePresentation *presentation)
{
    const RastanPipelineObserverInternal observer =
    {
        (void *)presentation, presentation_preflight,
        presentation_publish, NULL
    };
    return Rastan_PlayerPipelineRunInternal(state, services, &observer);
}
