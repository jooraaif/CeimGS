/*
 CeimGS - Lightning runtime

 Reconstruct native lightning state and animation updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_lightning_runtime.h"

static const uint16_t kBoltShapes[4] = {0x1516u,0x1517u,0x1518u,0x1519u};

uint16_t Rastan_LightningWaitTicks(uint16_t rngWord)
{
    return (uint16_t)((rngWord & 0x003Fu) + 0x0014u);
}

uint16_t Rastan_LightningCountdown(uint16_t oldStep1, int *expiredOut)
{
    uint16_t next = (uint16_t)(oldStep1 - 1u);
    if (expiredOut != 0)
        *expiredOut = (next == 0u);
    return next;
}

/* One random word supplies both the negative starting Y and the
 * viewport-relative X. Keep that relationship instead of drawing two
 * independent random numbers for the strike position. */
RastanLightningOrigin Rastan_LightningStrikeOrigin(
    uint16_t cameraX,
    uint16_t rngWord)
{
    RastanLightningOrigin o;
    o.y = (int16_t)(rngWord | 0xFFC0u);
    o.x = (int16_t)(uint16_t)(cameraX + ((rngWord >> 8) & 0x007Fu));
    return o;
}

RastanLightningPalette Rastan_LightningStrikePalette(void)
{
    RastanLightningPalette p = {0x0B00u, 0x0FD0u, 0x0F40u};
    return p;
}

RastanLightningPalette Rastan_LightningRestorePalette(void)
{
    RastanLightningPalette p = {0x0900u, 0x0F70u, 0x0C00u};
    return p;
}

const uint16_t *Rastan_LightningBoltShapes(void)
{
    return kBoltShapes;
}

RastanLightningStateRequest Rastan_LightningStateRequestFor(uint16_t action1)
{
    RastanLightningStateRequest r = {action1, 0u, 0u};
    switch (action1)
    {
    case RAST_LIGHTNING_WAIT_SETUP:
        r.nextAction1 = RAST_LIGHTNING_WAITING;
        break;
    case RAST_LIGHTNING_WAITING:
        r.nextAction1 = RAST_LIGHTNING_EVENT;
        break;
    case RAST_LIGHTNING_EVENT:
        r.nextAction1 = RAST_LIGHTNING_FLASH;
        r.requestEvent = 1u;
        r.tailEnterNext = 1u; /* explicitly proven fall-through */
        break;
    case RAST_LIGHTNING_FLASH:
        r.nextAction1 = RAST_LIGHTNING_RESTORE;
        break;
    case RAST_LIGHTNING_RESTORE:
        r.nextAction1 = RAST_LIGHTNING_WAIT_SETUP;
        break;
    default:
        break;
    }
    return r;
}
