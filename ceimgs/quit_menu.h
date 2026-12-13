/*
 CeimGS - Quit menu policy

 Host confirmation, return-to-title and process-exit command selection.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_QUIT_MENU_H
#define CEIMGS_QUIT_MENU_H

/* Windows host-only quit confirmation policy. The Apple IIgs engine does not
 * own process exit. VK_ESCAPE's stable virtual-key value is 0x1B. */
typedef enum CeimGSQuitAction
{
    CEIMGS_QUIT_NONE = 0,
    CEIMGS_QUIT_CONTINUE,
    CEIMGS_QUIT_TITLE,
    CEIMGS_QUIT_EXIT
} CeimGSQuitAction;

static inline CeimGSQuitAction CeimGS_QuitSelect(int playerGame, unsigned key)
{
    if (key == 0x1Bu)
        return CEIMGS_QUIT_CONTINUE;

    if (playerGame)
    {
        if (key == 'T')
            return CEIMGS_QUIT_TITLE;
        if (key == 'W')
            return CEIMGS_QUIT_EXIT;
        if (key == 'R')
            return CEIMGS_QUIT_CONTINUE;
    }
    else
    {
        /* Windows-exit confirmation: explicit YES/NO, with Escape also cancelling. */
        if (key == 'Y')
            return CEIMGS_QUIT_EXIT;
        if (key == 'N')
            return CEIMGS_QUIT_CONTINUE;
    }

    return CEIMGS_QUIT_NONE;
}

/* Host information/settings menus. Stable Win32 VK values, no OS dependency. */
typedef enum CeimGSSettingsPrompt
{
    CEIMGS_SETTINGS_NONE = 0,
    CEIMGS_SETTINGS_SOUND,
    CEIMGS_SETTINGS_HELP,
    CEIMGS_SETTINGS_KEYBOARD,
    CEIMGS_SETTINGS_JOYSTICK,
    CEIMGS_SETTINGS_CHEATS,
    CEIMGS_SETTINGS_PRESENTATION,
    CEIMGS_SETTINGS_GAMEPLAY
} CeimGSSettingsPrompt;

static inline CeimGSSettingsPrompt CeimGS_SettingsPromptForKey(unsigned key)
{
    switch (key)
    {
        case 0x70u:
            return CEIMGS_SETTINGS_HELP;
        case 0x71u:
            return CEIMGS_SETTINGS_KEYBOARD;
        case 0x72u:
            return CEIMGS_SETTINGS_JOYSTICK;
        case 0x73u:
            return CEIMGS_SETTINGS_SOUND;
        case 0x74u:
            return CEIMGS_SETTINGS_CHEATS;
        case 0x75u:
            return CEIMGS_SETTINGS_GAMEPLAY;
        case 0x7Bu:
            return CEIMGS_SETTINGS_PRESENTATION;
        default:
            return CEIMGS_SETTINGS_NONE;
    }
}

/* Manual pause is an independent host latch. A temporary modal menu owns
 * input without owning the latch; switching or closing a menu never clears
 * manual pause. The game receives the combined freeze state. */
typedef struct CeimGSHostPause
{
    unsigned manual;
    CeimGSSettingsPrompt settings;
    unsigned quit;
} CeimGSHostPause;

static inline int CeimGS_HostPauseHasMenu(const CeimGSHostPause *state)
{
    return state->settings != CEIMGS_SETTINGS_NONE || state->quit != 0u;
}

static inline unsigned CeimGS_HostPauseEffective(const CeimGSHostPause *state)
{
    return (unsigned)(state->manual != 0u || CeimGS_HostPauseHasMenu(state));
}

static inline unsigned CeimGS_HostPauseSetSettings(CeimGSHostPause *state,
    CeimGSSettingsPrompt menu)
{
    state->settings = menu;
    return CeimGS_HostPauseEffective(state);
}

static inline unsigned CeimGS_HostPauseSetQuit(CeimGSHostPause *state, unsigned open)
{
    state->quit = (unsigned)(open != 0u);
    return CeimGS_HostPauseEffective(state);
}

static inline unsigned CeimGS_HostPauseToggleManual(CeimGSHostPause *state)
{
    if (!CeimGS_HostPauseHasMenu(state))
        state->manual = !state->manual;

    return CeimGS_HostPauseEffective(state);
}

/* Nonmodal controls are legal during explicit pause, not inside a menu.
 * Key autorepeat must not flip a preference or repeatedly change scale. */
static inline int CeimGS_HostPauseAllowsToggle(const CeimGSHostPause *state, int repeat)
{
    return !repeat && !CeimGS_HostPauseHasMenu(state);
}

/* Nonmodal preference toggles: share one short presentation notice. */
typedef enum CeimGSToggle
{
    CEIMGS_TOGGLE_NONE = 0,
    CEIMGS_TOGGLE_AUTOFIRE,
    CEIMGS_TOGGLE_CAMERA,
    CEIMGS_TOGGLE_TICKER,
    CEIMGS_TOGGLE_SCALE_DOWN,
    CEIMGS_TOGGLE_SCALE_UP
} CeimGSToggle;

static inline CeimGSToggle CeimGS_ToggleForKey(unsigned key)
{
    switch (key)
    {
        case 0x76u:
            return CEIMGS_TOGGLE_TICKER;
        case 0x77u:
            return CEIMGS_TOGGLE_AUTOFIRE;
        case 0x78u:
            return CEIMGS_TOGGLE_SCALE_DOWN;
        case 0x79u:
            return CEIMGS_TOGGLE_SCALE_UP;
        case 0x7Au:
            return CEIMGS_TOGGLE_CAMERA;
        default:
            return CEIMGS_TOGGLE_NONE;
    }
}

/* F4 sound menu: selection closes it, cancel retains current profile.
 * VK_F4=0x73 and VK_ESCAPE=0x1B. No Windows dependency. */
typedef enum CeimGSSoundAction
{
    CEIMGS_SOUND_NONE = 0,
    CEIMGS_SOUND_CANCEL,
    CEIMGS_SOUND_ORIGINAL,
    CEIMGS_SOUND_ENHANCED
} CeimGSSoundAction;

static inline CeimGSSoundAction CeimGS_SoundSelect(unsigned key)
{
    if (key == 'O')
        return CEIMGS_SOUND_ORIGINAL;
    if (key == 'E')
        return CEIMGS_SOUND_ENHANCED;
    if (key == 0x1Bu || key == 0x73u)
        return CEIMGS_SOUND_CANCEL;

    return CEIMGS_SOUND_NONE;
}

/* F12 presentation mode selection; independent of camera and audio. */
typedef enum CeimGSPresentationAction
{
    CEIMGS_PRESENTATION_NONE = 0,
    CEIMGS_PRESENTATION_CANCEL,
    CEIMGS_PRESENTATION_ORIGINAL,
    CEIMGS_PRESENTATION_ENHANCED,
    CEIMGS_PRESENTATION_WATER
} CeimGSPresentationAction;

static inline CeimGSPresentationAction CeimGS_PresentationSelect(unsigned key)
{
    if (key == 'O')
        return CEIMGS_PRESENTATION_ORIGINAL;
    if (key == 'E')
        return CEIMGS_PRESENTATION_ENHANCED;
    if (key == 'W')
        return CEIMGS_PRESENTATION_WATER;
    if (key == 0x1Bu || key == 0x7Bu)
        return CEIMGS_PRESENTATION_CANCEL;

    return CEIMGS_PRESENTATION_NONE;
}

/* F6 selects gameplay mode immediately between updates; Escape/F6 cancels. */
typedef enum CeimGSGameplayAction
{
    CEIMGS_GAMEPLAY_NONE = 0,
    CEIMGS_GAMEPLAY_CANCEL,
    CEIMGS_GAMEPLAY_SELECT_ORIGINAL,
    CEIMGS_GAMEPLAY_SELECT_ENHANCED
} CeimGSGameplayAction;

static inline CeimGSGameplayAction CeimGS_GameplaySelect(unsigned key)
{
    if (key == 'O')
        return CEIMGS_GAMEPLAY_SELECT_ORIGINAL;
    if (key == 'E')
        return CEIMGS_GAMEPLAY_SELECT_ENHANCED;
    if (key == 0x1Bu || key == 0x75u)
        return CEIMGS_GAMEPLAY_CANCEL;

    return CEIMGS_GAMEPLAY_NONE;
}

/* Selected row 0=MUSIC, 1=SFX. Arrow keys or +/- (main/numeric keypad).
 * Return nonzero for a consumed settings key, including at the limits. */
static inline int CeimGS_SoundAdjust(unsigned key, unsigned *row, unsigned *music, unsigned *sfx)
{
    unsigned *level;

    if (key == 0x26u || key == 0x28u)
    {
        *row = key == 0x28u ? 1u : 0u;
        return 1;
    }

    level = *row == 0u ? music : sfx;

    if (key == 0x25u || key == 0xBDu || key == 0x6Du)
    {
        if (*level > 0u)
            --*level;
        return 1;
    }

    if (key == 0x27u || key == 0xBBu || key == 0x6Bu)
    {
        if (*level < 10u)
            ++*level;
        return 1;
    }

    return 0;
}

#endif
