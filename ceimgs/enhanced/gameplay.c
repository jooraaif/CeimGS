/*
 CeimGS - Gameplay mode selection

 Resolve the selected mode while keeping attract demos in Original mode.
 See LEGAL.md for copyright and licensing information.
*/

#include "gameplay.h"

CeimGSGameplayMode CeimGS_GameplayModeForSession(unsigned enhanced, unsigned demo)
{
    return enhanced == 1u && demo == 0u ? CEIMGS_GAMEPLAY_ENHANCED : CEIMGS_GAMEPLAY_ORIGINAL;
}
