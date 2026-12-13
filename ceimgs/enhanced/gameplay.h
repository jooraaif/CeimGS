/*
 CeimGS - Gameplay mode interface

 Mode definitions and session-level selection interface.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_ENHANCED_GAMEPLAY_H
#define CEIMGS_ENHANCED_GAMEPLAY_H

/* Optional CeimGS policies never redefine the original Apple IIgs engine. */
typedef enum CeimGSGameplayMode
{
    CEIMGS_GAMEPLAY_ORIGINAL = 0,
    CEIMGS_GAMEPLAY_ENHANCED
} CeimGSGameplayMode;

/* Resolve current player preference at startup or a mode change. Demos stay Original. */
CeimGSGameplayMode CeimGS_GameplayModeForSession(unsigned enhanced, unsigned demo);

#endif
