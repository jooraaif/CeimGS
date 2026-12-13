/*
 CeimGS - DCBSKEL terrain interaction interface

 Types and declarations for dcbskel terrain interaction.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBSKEL_TERRAIN_H
#define RASTAN_DCBSKEL_TERRAIN_H
#include "rastan_dcbskel_runtime.h"
#include "../mechanics/rastan_terrain_classifier.h"
#include "../mechanics/rastan_terrain_primitives.h"
RastanTerrainProbeSetup Rastan_GoatTerrainSetup(const RastanDcbView*);
RastanTerrainProbeSetup Rastan_SkeletonTerrainSetup(const RastanDcbView*);
RastanGroundClassResult Rastan_DcbskelClassifyGround(
 const RastanDcbView*, const RastanTerrainProbeSetup*, const RastanTerrainMemory*);
RastanTerrain368CResult Rastan_DcbskelLandingProbe(
 const RastanTerrainProbeSetup*, const RastanTerrainMemory*);
#endif
