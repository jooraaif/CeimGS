/*
 CeimGS - Actor view event gating interface

 Types and declarations for actor view event gating.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCB_VIEW_EVENT_GATE_H
#define RASTAN_DCB_VIEW_EVENT_GATE_H

#include <stdbool.h>
#include <stdint.h>

#include "../dcb/rastan_dcb_runtime.h"

enum
{
    RAST_DCB_VIEW_EVENT_GATE_ADDR = 0x4575,
    RAST_DCB_VIEW_EVENT_BIAS = 0x0020,
    RAST_DCB_VIEW_EVENT_WIDTH = 0x00C0,
    RAST_DCB_VIEW_EVENT_HEIGHT = 0x00E0
};

enum
{
    RAST_VIEW_EVENT_ROCK_A = 0x11C8,
    RAST_VIEW_EVENT_ROCK_X = 0xFFFF,
    RAST_VIEW_EVENT_ROCK_Y = 0xFF04,

    RAST_VIEW_EVENT_ICICLE_A = 0x7024,
    RAST_VIEW_EVENT_ICICLE_X = 0xC0C0,
    RAST_VIEW_EVENT_ICICLE_Y = 0x8001,

    RAST_VIEW_EVENT_IMPACT_A = 0x802D,
    RAST_VIEW_EVENT_IMPACT_X = 0xFFFF,
    RAST_VIEW_EVENT_IMPACT_Y = 0xFF03,

    RAST_VIEW_EVENT_PEST8_A = 0x11EC,
    RAST_VIEW_EVENT_PEST8_X = 0xFFFF,
    RAST_VIEW_EVENT_PEST8_Y = 0x8003,

    RAST_VIEW_EVENT_PEST0_A = 0x02DF,
    RAST_VIEW_EVENT_PEST0_X = 0xFFFF,
    RAST_VIEW_EVENT_PEST0_Y = 0x8002
};

typedef void (*RastanDcbViewEventSfxFn)(
    uint16_t dcb,
    uint16_t rawA,
    uint16_t rawX,
    uint16_t rawY,
    void *user);

typedef struct RastanDcbViewEventServices
{
    uint16_t viewX;
    uint16_t viewY;
    /* Raw DP $44 is retained mechanically; only commercial caller $C48C tests bit 2. */
    uint16_t rawDp44;

    RastanDcbViewEventSfxFn sampledSfx;
    void *sampledSfxUser;
    RastanDcbViewEventSfxFn waveSfx;
    void *waveSfxUser;
} RastanDcbViewEventServices;

/*
 * Exact Carry-clear predicate of resident RASTAN1 $02:4575..$45A2.
 * DP $6E/$70 are the already-proven view X/Y words. The routine tests the
 * current DCB position after a +$20 anchor bias against a $C0 x $E0 window.
 */
bool Rastan_DcbViewEventAllowed(
    int16_t dcbX,
    int16_t dcbY,
    uint16_t viewX,
    uint16_t viewY);

bool Rastan_DcbViewEventAllowedView(
    const RastanDcbView *dcb,
    uint16_t viewX,
    uint16_t viewY);

/* Exact five commercial $4575 consumer policies. Return true iff SFX was emitted. */
bool Rastan_DcbViewEventEmitRock(
    RastanDcbIndex dcb,
    const RastanDcbView *view,
    const RastanDcbViewEventServices *services);

bool Rastan_DcbViewEventEmitIcicle(
    RastanDcbIndex dcb,
    const RastanDcbView *view,
    const RastanDcbViewEventServices *services);

bool Rastan_DcbViewEventEmitImpact(
    RastanDcbIndex dcb,
    const RastanDcbView *view,
    const RastanDcbViewEventServices *services);

bool Rastan_DcbViewEventEmitPest8(
    RastanDcbIndex dcb,
    const RastanDcbView *view,
    const RastanDcbViewEventServices *services);

bool Rastan_DcbViewEventEmitPest0(
    RastanDcbIndex dcb,
    const RastanDcbView *view,
    const RastanDcbViewEventServices *services);

#endif
