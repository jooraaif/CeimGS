/*
 CeimGS - Swinging rope dispatch interface

 Types and declarations for swinging rope dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SWINGING_ROPE_SCHEDULER_H
#define RASTAN_SWINGING_ROPE_SCHEDULER_H

#include <stdint.h>

#include "rastan_swinging_rope_runtime.h"
#include "../dcb/rastan_dcb_runtime.h"

enum
{
    RAST_SWINGING_ROPE_TYPE = 0x0052,
    RAST_ROPE_RENDER_SERVICE = 0x039A69u,
    RAST_ROPE_PROFILE_BASE_TABLE = 0x039C87u,
    RAST_ROPE_PROFILE_DATA_BASE = 0x030000u,
    RAST_ROPE_PHASE_MAX = 0x3000u
};

typedef enum RastanSwingingRopeScheduledResult
{
    RAST_ROPE_SCHEDULED_UNSUPPORTED = 0,
    RAST_ROPE_SCHEDULED_UPDATED,
    RAST_ROPE_SCHEDULED_DETACHED,
    RAST_ROPE_SCHEDULED_LOCKED_OUT,
    RAST_ROPE_SCHEDULED_ATTACHED,
    RAST_ROPE_SCHEDULED_FOLLOWING
} RastanSwingingRopeScheduledResult;

typedef uint16_t (*RastanRopeReadWord24Fn)(uint32_t address, void *user);
typedef void (*RastanRopeRendererFn)(
    uint16_t selectorEven, uint16_t screenX, uint16_t screenY, void *user);
typedef void (*RastanRopeRawServiceFn)(
    uint32_t address, uint16_t a, uint16_t x, uint16_t y, void *user);

typedef struct RastanSwingingRopeSchedulerContext
{
    uint16_t cameraX;      /* raw DP $6E */
    uint16_t cameraY;      /* raw DP $70 */
    uint16_t currentFrame; /* raw DP $44 */

    /* Exact raw outputs written by handler $773B at DP $A0/$A2. */
    uint16_t *playerDeltaX;
    uint16_t *playerDeltaY;

    RastanRopeReadWord24Fn readWord24;
    void *readUser;

    /* Pass312: mandatory Pass147 semantic backend for $03:9A69. */
    RastanRopeRendererFn callRenderer;
    void *rendererUser;

    /* Historical ABI field. Rastan_SwingingRopeScheduledStep() never calls it. */
    RastanRopeRawServiceFn callRawService;
    void *serviceUser;
} RastanSwingingRopeSchedulerContext;

typedef struct RastanRopePhaseProjection
{
    uint16_t selectorEven;
    uint16_t profileBase;
    uint16_t profileNext;
    uint16_t verticalSpan;
} RastanRopePhaseProjection;

/* Exact high-byte selector and $9C87/$9C89 span arithmetic. */
RastanRopePhaseProjection Rastan_RopeProjectPhase(
    uint16_t phase,
    RastanRopeReadWord24Fn readWord24,
    void *readUser);

/* Exact reflected phase update at $7770-$77A9. */
void Rastan_RopeAdvancePhase(RastanDcbView *rope);

RastanSwingingRopeScheduledResult Rastan_SwingingRopeScheduledStep(
    RastanDcbIndex dcb,
    RastanSwingingRopeSchedulerContext *ctx);

#endif
