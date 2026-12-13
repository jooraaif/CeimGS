/*
 CeimGS - Chimera runtime interface

 Types and declarations for chimera runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CHIMERA_RUNTIME_H
#define RASTAN_CHIMERA_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"
#include "rastan_chimera_kemmler.h"

enum
{
    RAST_CHIMERA_FACE_POSITIVE = 0x8000,
    RAST_CHIMERA_FACE_NEGATIVE = 0x0000,
    RAST_CHIMERA_BODY_REWARD = 3,

    RAST_SHARED_IMPACT_TYPE = 0x24
};

typedef struct RastanChimeraFrame
{
    RastanShapeId primaryShape;
    bool spawnFireball;
    RastanChimeraFireballSpawn fireball;
    bool attackEnded;
} RastanChimeraFrame;

typedef struct RastanFireballFrame
{
    RastanShapeId shape;
    bool convertedToImpact;
} RastanFireballFrame;

RastanDcbIndex Rastan_ChimeraConstruct(int16_t spawnX, int16_t incomingY, int16_t playerX);

/* Exact sign/facing helper used repeatedly by $26. */
void Rastan_ChimeraSyncFace(RastanDcbView *chimera);

/*
 * Apply the exact $A2C9 return class consumed by Action1 $02.
 * `auxCount` is the Y-register value returned for class 2.
 */
void Rastan_ChimeraApplyGroundQuery(
    RastanDcbView *chimera,
    RastanChimeraGroundQueryResult result,
    uint16_t auxCount);

/* State-local movement. These retain same-update tail transitions. */
void Rastan_ChimeraAdvanceLeapRise(RastanDcbView *chimera);
void Rastan_ChimeraAdvanceLeapFall(RastanDcbView *chimera);
void Rastan_ChimeraAdvanceLedgeStart(RastanDcbView *chimera);
void Rastan_ChimeraAdvanceLedgeContinue(
    RastanDcbView *chimera, bool terrainContact, int16_t rawDp0E);
void Rastan_ChimeraAdvanceStepUp(RastanDcbView *chimera);
void Rastan_ChimeraAdvanceStepSettle(RastanDcbView *chimera);

/* $A9AF..$A9C5 exact 12-update ground animation. */
RastanShapeId Rastan_ChimeraAdvanceGroundAnimation(RastanDcbView *chimera);

/*
 * $ACA1 attack chooser. On success it immediately enters attack frame 0.
 * `rngWord` is the shipping RNG value consumed by AND #$000F.
 */
bool Rastan_ChimeraTryBeginAttack(
    RastanDcbView *chimera,
    int16_t playerX, int16_t playerY,
    uint16_t rngWord,
    RastanChimeraFrame *frameOut);

/* $AC02..$AC40 active attack progression. */
RastanChimeraFrame Rastan_ChimeraAdvanceAttack(
    RastanDcbView *chimera, uint16_t fireballVariantRng);

/*
 * `$28` exact ballistic/drop controller arithmetic.
 * `blocked` is the matching shipping directional terrain-query outcome for
 * Action1 $00/$02/$04/$06. `groundContact` is the $368C carry result in $08.
 */
RastanFireballFrame Rastan_ChimeraFireballAdvance(
    RastanDcbView *fireball,
    bool blocked,
    bool groundContact);

/* Exact current horizontal delta selected from $AF69/$AF91/$AFB9/$AFE1. */
int16_t Rastan_ChimeraFireballCurrentDeltaX(
    const RastanDcbView *fireball);

#endif

