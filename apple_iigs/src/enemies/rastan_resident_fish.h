/*
 CeimGS - Resident fish behavior interface

 Types and declarations for resident fish behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RESIDENT_FISH_H
#define RASTAN_RESIDENT_FISH_H

#include <stdint.h>

enum
{
    RAST_FISH_TYPE = 0x48,
    RAST_FISH_SCORE_UNITS = 4,
    RAST_FISH_SHAPE_SET = 2,
    RAST_FISH_SHAPE_BASE = 0x0E0B
};

extern const uint16_t g_rastanFishActionHandlers[12];

#endif
