/*
 CeimGS - Goat Man and Skeleton collision interface

 Collision records and body and attack service declarations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBSKEL_COLLISION_H
#define RASTAN_DCBSKEL_COLLISION_H
#include <stdbool.h>
#include <stdint.h>
#include "rastan_dcbskel_runtime.h"
#include "../mechanics/rastan_collision_runtime.h"

typedef struct RastanDcbskelCollisionOutcome
{
 uint16_t resultWord;
 RastanCollisionActions actions;
 bool survived;
 bool killed;
}RastanDcbskelCollisionOutcome;

extern const RastanCollisionBodyRecord g_rastanGoatBodyTemplate;
extern const RastanCollisionBodyRecord g_rastanSkeletonBodyTemplate;
extern const RastanCollisionSecondaryRecord g_rastanSkeletonAttackSecondary[2][9];

RastanDcbskelCollisionOutcome Rastan_GoatBodyCollision(
 RastanDcbView*, RastanCollisionInput*);
RastanDcbskelCollisionOutcome Rastan_GoatAttackCollision(
 RastanDcbView*, RastanCollisionInput*);
RastanDcbskelCollisionOutcome Rastan_SkeletonBodyCollision(
 RastanDcbView*, RastanCollisionInput*);
RastanDcbskelCollisionOutcome Rastan_SkeletonAttackCollision(
 RastanDcbView*, RastanCollisionInput*);
#endif
