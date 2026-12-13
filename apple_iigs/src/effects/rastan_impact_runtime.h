/*
 CeimGS - Impact effect runtime interface

 Types and declarations for impact effect runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_IMPACT_RUNTIME_H
#define RASTAN_IMPACT_RUNTIME_H
#include <stdbool.h>
#include "../dcb/rastan_dcb_runtime.h"

typedef struct RastanImpactFrame
{
    bool firstFrameSetup;
    bool draw;
    RastanShapeId shape;
    bool freeNow;
} RastanImpactFrame;

/* Exact controller-local timing of resident type $24 handler $B7BF. */
RastanImpactFrame Rastan_ImpactAdvance(RastanDcbView *impact);
#endif
