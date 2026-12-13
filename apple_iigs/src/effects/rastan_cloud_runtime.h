/*
 CeimGS - Cloud effect runtime interface

 Types and declarations for cloud effect runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CLOUD_RUNTIME_H
#define RASTAN_CLOUD_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"

typedef struct RastanCloudPuff
{
    int16_t x;
    int16_t y;
    RastanShapeId shape;
} RastanCloudPuff;

typedef struct RastanCloudDrawList
{
    RastanCloudPuff puff[7];
    uint16_t count;
} RastanCloudDrawList;

typedef struct RastanCloudUpdateResult
{
    bool collisionActive;
    bool transitionSound;
} RastanCloudUpdateResult;

typedef struct RastanCloudCollisionRaw
{
    int16_t x0;
    int16_t x1;
    int16_t y0;
    int16_t y1;
    uint16_t raw0C;
    uint16_t raw0E;
} RastanCloudCollisionRaw;

enum
{
    RAST_CLOUD_TYPE = 0x60,
    RAST_CLOUD_HANDLER = 0x790E,
    RAST_CLOUD_DAMAGE = 8
};

extern const RastanCloudCollisionRaw g_rastanCloudCollisionRaw;

/* Exact controller-local type-$60 update. rngWord is consumed only in Action1 $00. */
RastanCloudUpdateResult Rastan_CloudUpdate(
    RastanDcbView *cloud,
    uint16_t rngWord,
    int16_t scrollX,
    int16_t scrollY,
    RastanCloudDrawList *draw);

#endif
