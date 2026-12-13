/*
 CeimGS - Platform and torch runtime interface

 Types and declarations for platform and torch runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLATFORM_TORCH_RUNTIME_H
#define RASTAN_PLATFORM_TORCH_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"

enum
{
    RAST_BOBBING_PLATFORM_TYPE = 0x18,
    RAST_TORCH_PAIR_TYPE = 0x30,

    RAST_BOBBING_OUTWARD = 0x00,
    RAST_BOBBING_INWARD  = 0x02,
    RAST_BOBBING_HOLD    = 0x04,

    RAST_BOBBING_LIMIT = 0x40,
    RAST_PLATFORM_COLLISION_TEMPLATE = 0x8212
};

typedef struct RastanBobbingPlatformFrame
{
    uint16_t displacement;
    uint16_t renderSpan;
    bool collisionActive;
    uint16_t rawCollisionTemplate;

    /* Shipping skin lanes used by the multipart renderer. */
    RastanShapeId shapeA; /* Action2 / $2CA1 */
    RastanShapeId shapeB; /* XTRA4 / $3151 */
    RastanShapeId shapeC; /* XTRA5 / $31C9 */
} RastanBobbingPlatformFrame;

typedef struct RastanTorchPairFrame
{
    int16_t x1;
    int16_t x2;
    int16_t y;
    RastanShapeId shape;
    uint16_t phase;
} RastanTorchPairFrame;

/* $5F5F common allocator-local initialization. */
void Rastan_BobbingPlatformInit(RastanDcbView *platform);

/* $67D5 exact three-state controller-local behavior. */
RastanBobbingPlatformFrame Rastan_BobbingPlatformAdvance(
    RastanDcbView *platform);

/* $431E exact synchronized two-point renderer timing. */
RastanTorchPairFrame Rastan_TorchPairAdvance(
    RastanDcbView *torchPair);

#endif
