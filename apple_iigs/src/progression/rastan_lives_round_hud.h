/*
 CeimGS - Lives and round display interface

 Types and declarations for lives and round display.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_LIVES_ROUND_HUD_H
#define RASTAN_LIVES_ROUND_HUD_H

#include <stdbool.h>
#include <stdint.h>

typedef struct RastanNumericHudField
{
    uint16_t value;
    uint16_t x;
    uint16_t y;
    uint16_t formatterAddress;
    uint16_t rendererAddress;
    uint16_t rendererY;
} RastanNumericHudField;

typedef struct RastanLivesRoundHudPlan
{
    uint16_t trampolineOperandAddress;
    uint16_t temporaryRendererTarget;
    uint16_t restoreRendererTarget;
    RastanNumericHudField reserveLives;
    RastanNumericHudField round;
} RastanLivesRoundHudPlan;

/* Exact resident $02:0AC0 display contract. Valid gameplay phases are 0..11. */
bool Rastan_BuildLivesRoundHudPlan(
    uint16_t reserveLives,
    uint16_t phase,
    RastanLivesRoundHudPlan *plan);

#endif
