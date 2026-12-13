/*
 CeimGS - Attract mode control interface

 Types and declarations for attract mode control.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_ATTRACT_CONTROL_H
#define RASTAN_ATTRACT_CONTROL_H
#include "rastan_player_move.h"
#include "mechanics/rastan_terrain_primitives.h"
/* Released RASTAN1 $9B95-$9BFD: procedural attract input, not a recording. */
void Rastan_AttractControlSample(const RastanPlayerMoveState *player,
    const RastanTerrainMemory *terrain, uint16_t (*rng)(void *), void *user,
    bool inputObserved, uint16_t frameCounter, uint16_t *transitionRequest,
    RastanPlayerMoveInputSample *out);
#endif
