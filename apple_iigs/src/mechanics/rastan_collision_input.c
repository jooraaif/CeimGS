/*
 CeimGS - Collision input preparation

 Prepare native collision input records and parameters.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_collision_runtime.h"
#include "dcb/rastan_dcb_runtime.h"
#include "rastan_player_slot0.h"
#include <string.h>



bool Rastan_BuildCollisionInput(
    const RastanCollisionSharedState* shared,
    RastanCollisionInput* input)
{
    RastanDcbView player;
    const RastanPlayerOffenseState* offense;

    if (shared == 0 || input == 0 || shared->offense == 0
        || shared->rodBroadcastEnemyType == 0)
        return false;

    if (shared->services != 0 &&
        (shared->services->currentTarget == 0 ||
         shared->services->contactDamage == 0 ||
         shared->services->secondaryDamage == 0 ||
         shared->services->targetHitSpark == 0))
        return false;

    player = Rastan_DcbRead(0u);
    if (player.type != 0u)
        return false;

    offense = shared->offense;
    memset(input, 0, sizeof(*input));
    input->playerAction1 = player.action1;
    input->playerX = (uint16_t)player.x;
    input->playerY = (uint16_t)player.y;
    input->meleeDamage = offense->damage;
    input->meleeRect.left = offense->left;
    input->meleeRect.right = offense->right;
    input->meleeRect.top = offense->top;
    input->meleeRect.bottom = offense->bottom;
    input->meleeSparkX = offense->sparkX;
    input->meleeSparkY = offense->sparkY;
    input->rodBroadcastType = *shared->rodBroadcastEnemyType;
    if (shared->services != 0)
        input->liveShared = shared;
    return true;
}