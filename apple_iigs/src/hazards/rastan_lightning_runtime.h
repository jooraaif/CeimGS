/*
 CeimGS - Lightning runtime interface

 Types and declarations for lightning runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_LIGHTNING_RUNTIME_H
#define RASTAN_LIGHTNING_RUNTIME_H

#include <stdint.h>

enum
{
    RAST_LIGHTNING_WAIT_SETUP = 0x00,
    RAST_LIGHTNING_WAITING    = 0x02,
    RAST_LIGHTNING_EVENT      = 0x04,
    RAST_LIGHTNING_FLASH      = 0x06,
    RAST_LIGHTNING_RESTORE    = 0x08
};

typedef struct RastanLightningOrigin
{
    int16_t x;
    int16_t y;
} RastanLightningOrigin;

typedef struct RastanLightningPalette
{
    uint16_t word9E2A;
    uint16_t word9E34;
    uint16_t word9E36;
} RastanLightningPalette;

typedef struct RastanLightningStateRequest
{
    uint16_t nextAction1;
    uint8_t requestEvent;
    uint8_t tailEnterNext;
} RastanLightningStateRequest;

/* Exact $00 random wait: (RNG & $003F) + $0014. */
uint16_t Rastan_LightningWaitTicks(uint16_t rngWord);

/* Raw 16-bit DEC semantics for state $02. */
uint16_t Rastan_LightningCountdown(uint16_t oldStep1, int *expiredOut);

/* One shipping RNG word supplies both X and Y at the $02->$04 transition. */
RastanLightningOrigin Rastan_LightningStrikeOrigin(
    uint16_t cameraX,
    uint16_t rngWord);

RastanLightningPalette Rastan_LightningStrikePalette(void);
RastanLightningPalette Rastan_LightningRestorePalette(void);

/* Exact group-$15 bolt shape IDs used by $7ECC/$7EE3. */
const uint16_t *Rastan_LightningBoltShapes(void);

/* Proven state transitions; only $04->$06 is proven same-update fall-through. */
RastanLightningStateRequest Rastan_LightningStateRequestFor(uint16_t action1);

#endif
