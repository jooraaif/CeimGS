/*
 CeimGS - Internal player pipeline observation

 Private observer callbacks for host frame integration.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PIPELINE_OBSERVER_INTERNAL_H
#define RASTAN_PIPELINE_OBSERVER_INTERNAL_H
#include "rastan_player_pipeline.h"
/* Host-only internal seam. No original service layout or retail owner changes. */
/* Keep the host-only result values outside the original public enum 0..8. */
enum
{
    RASTAN_PIPELINE_HOST_PRESENTATION_UNAVAILABLE = 9,
    RASTAN_PIPELINE_HOST_PUBLICATION_FAILED = 10,
    RASTAN_PIPELINE_HOST_PUBLICATION_AND_RESTORE_FAILED = 11
};
typedef struct RastanPipelineObserverInternal
{
    void *context;
    RastanPlayerPipelineResult (*preflight)(
        const RastanPlayerPipelineServices *services, void *context);
    int (*publish)(void *context); /* 0 means observer reported failure. */
    void (*recordRestore)(RastanFrameShapesStatus status, void *context);
} RastanPipelineObserverInternal;
RastanPlayerPipelineResult Rastan_PlayerPipelineRunInternal(
    RastanPlayerPipelineState *state,
    const RastanPlayerPipelineServices *services,
    const RastanPipelineObserverInternal *observer);
#endif
