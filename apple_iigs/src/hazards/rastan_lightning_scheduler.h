/*
 CeimGS - Lightning dispatch interface

 Types and declarations for lightning dispatch.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_LIGHTNING_SCHEDULER_H
#define RASTAN_LIGHTNING_SCHEDULER_H

#include <stdint.h>
#include "../audio/rastan_audio_services.h"

#include "rastan_lightning_runtime.h"
#include "../dcb/rastan_dcb_runtime.h"

enum
{
    RAST_LIGHTNING_TYPE = 0x006C,
    RAST_LIGHTNING_EVENT_SERVICE = 0x030087u,
    RAST_LIGHTNING_EVENT_A = 0x0540u,
    RAST_LIGHTNING_EVENT_X = 0xFFFFu,
    RAST_LIGHTNING_EVENT_Y = 0xFE05u,

    RAST_LIGHTNING_PALETTE_9E2A = 0xE19E2Au,
    RAST_LIGHTNING_PALETTE_9E34 = 0xE19E34u,
    RAST_LIGHTNING_PALETTE_9E36 = 0xE19E36u,

    RAST_LIGHTNING_LOOKUP_B1 = 0x03E0B1u,
    RAST_LIGHTNING_LOOKUP_B2 = 0x03E0B2u
};

typedef enum RastanLightningScheduledResult
{
    RAST_LIGHTNING_SCHEDULED_UNSUPPORTED = 0,
    RAST_LIGHTNING_SCHEDULED_UPDATED,
    RAST_LIGHTNING_SCHEDULED_WAITING,
    RAST_LIGHTNING_SCHEDULED_STRIKE_ARMED,
    RAST_LIGHTNING_SCHEDULED_RENDERED,
    RAST_LIGHTNING_SCHEDULED_RESTORED
} RastanLightningScheduledResult;

typedef uint16_t (*RastanLightningRngFn)(void *user);
typedef uint16_t (*RastanLightningReadWord24Fn)(uint32_t address, void *user);
typedef void (*RastanLightningWriteWord24Fn)(uint32_t address, uint16_t value, void *user);
typedef void (*RastanLightningRawServiceFn)(uint32_t address, uint16_t a, uint16_t x, uint16_t y, void *user);
typedef void (*RastanLightningSubmitShapeFn)(RastanDcbIndex dcb, uint16_t shape, int16_t x, int16_t y, void *user);

typedef struct RastanLightningSchedulerContext
{
    uint16_t cameraX; /* raw DP $6E value used by shipping state $02 */

    RastanLightningRngFn rng;
    void *rngUser;

    RastanLightningReadWord24Fn readWord24;
    void *readUser;

    RastanLightningWriteWord24Fn writeWord24;
    void *writeUser;

    const RastanAudioServices *audioServices;

    /* Historical ABI only; Pass185 never selects this raw audio callback. */
    RastanLightningRawServiceFn callRawService;
    void *serviceUser;

    RastanLightningSubmitShapeFn submitShape;
    void *shapeUser;
} RastanLightningSchedulerContext;

typedef struct RastanLightningProjection
{
    uint16_t lookupAddressLow16;
    uint16_t lookupIndex;
    uint16_t lookupWord;
    uint16_t phaseY;
    uint16_t tempX;
    uint16_t tempY;
    uint8_t renderVisible;
    uint8_t renderTopSegment;
} RastanLightningProjection;

/* Exact $7E59-$7EA6 bolt projection, preserving the raw $03:E0B1/$03:E0B2 table. */
RastanLightningProjection Rastan_LightningProjectBolt(
    uint16_t rawX,
    uint16_t rawY,
    RastanLightningReadWord24Fn readWord24,
    void *readUser);

RastanLightningScheduledResult Rastan_LightningScheduledStep(
    RastanDcbIndex dcb,
    RastanLightningSchedulerContext *ctx);

#endif
