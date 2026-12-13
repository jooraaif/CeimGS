/*
 CeimGS - Initial viewport rendering interface

 Types and declarations for initial viewport rendering.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_INITIAL_VIEWPORT_H
#define RASTAN_INITIAL_VIEWPORT_H

#include <stdbool.h>
#include <stdint.h>

/* Released RASTAN1/RASTAN2 addresses and constants. */
enum
{
    RASTAN_PHASE_COUNT = 12u,
    RASTAN_CHECKPOINT_PALETTE_SHADOW = 0x019E20u,
    RASTAN_CHECKPOINT_PALETTE_BYTES = 32u,
    RASTAN_VIEWPORT_STRIDE = 0x00A0u,
    RASTAN_VIEWPORT_X_BIAS = 0x0080u,
    RASTAN_VIEWPORT_STACK_ADDRESS = 0x2F8Fu,
    RASTAN_UPDATEH_ENTRY24 = 0x03E712u
};

typedef void (*RastanViewportWrite8Fn)(
    uint32_t address24,
    uint8_t value,
    void *user);

typedef struct RastanInitialViewportCall
{
    uint16_t stride;          /* DP $0C before final $03:E712 */
    uint16_t x;               /* caller X = viewX + $80 + incoming C */
    uint16_t y;               /* caller Y = viewY */
    uint16_t stackAddress;    /* caller A = $2F8F */
    uint32_t updateHEntry24;  /* final retail $03:E712 */
    bool carryIn;             /* exact input C consumed by ADC #$0080 */
} RastanInitialViewportCall;

/* Final $02:296C: clear 16 words / 32 bytes at shadow palette $01:9E20. */
void Rastan_ClearCheckpointPalette(
    RastanViewportWrite8Fn write8,
    void *user);

/*
 * Exact carry result of final $02:26E6 for valid phase 0..11.
 * Nonnegative phase auxiliary-table entries execute the copy loop and return
 * through CPX #0 (C=1); $FFFF entries branch directly and preserve C=0.
 */
bool Rastan_PhasePrepCarry(uint16_t phase);

/* Final $02:03C7 call contract, with carry explicit rather than normalized. */
RastanInitialViewportCall Rastan_BuildInitialViewportCall(
    uint16_t viewX,
    uint16_t viewY,
    bool carryIn);

/* Exact Pass-63 same-phase path: $26E6 -> $296C -> $03C7. */
RastanInitialViewportCall Rastan_BuildRespawnViewportCall(
    uint16_t phase,
    uint16_t viewX,
    uint16_t viewY);

#endif
