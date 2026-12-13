/*
 CeimGS - Host command recognition

 Cheat phrase recognition and keyboard command routing.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_COMMANDS_H
#define CEIMGS_COMMANDS_H
#include <string.h>
/* Host commands only: consume matching prefix letters before gameplay keys
 * or M mute. Windows autorepeat must never supply extra phrase characters. */
typedef struct CeimGSCommands
{
    char prefix[20];
    unsigned length;
} CeimGSCommands;

enum
{
    RASTAN_COMMAND_NONE,
    RASTAN_COMMAND_TYPING,
    RASTAN_COMMAND_INVULNERABILITY,
    RASTAN_COMMAND_SKIP
};

static inline unsigned CeimGS_CommandKey(CeimGSCommands *s, unsigned key, int repeat)
{
    static const char inv[] = "DEATHDEFIER", skip[] = "LEAPFROGGER";

    if (key >= 'a' && key <= 'z')
        key -= 32u;

    /* New command phrases begin with D and L; historical S/I do not. */
    if (repeat)
        return s->length || key == 'D' || key == 'L'
            ? RASTAN_COMMAND_TYPING : RASTAN_COMMAND_NONE;

    if (key < 'A' || key > 'Z')
    {
        s->length = 0u;
        return RASTAN_COMMAND_NONE;
    }

    s->prefix[s->length++] = (char)key;
    s->prefix[s->length] = 0;

    if (strncmp(inv, s->prefix, s->length) != 0 && strncmp(skip, s->prefix, s->length) != 0)
    {
        /* A mistyped prefix can restart immediately at either initial. */
        s->length = (key == 'D' || key == 'L') ? 1u : 0u;
        s->prefix[0] = (char)key;
        s->prefix[s->length] = 0;
        return s->length ? RASTAN_COMMAND_TYPING : RASTAN_COMMAND_NONE;
    }

    if (strcmp(s->prefix, inv) == 0)
    {
        s->length = 0u;
        return RASTAN_COMMAND_INVULNERABILITY;
    }

    if (strcmp(s->prefix, skip) == 0)
    {
        s->length = 0u;
        return RASTAN_COMMAND_SKIP;
    }

    return RASTAN_COMMAND_TYPING;
}

/* D starts DEATHDEFIER but is also the Windows right-movement control.
 * Forward that first D to gameplay while tracking the cheat prefix.
 * Later D letters inside the command remain consumed as cheat input. */
static inline int CeimGS_CommandFeedsGameplayMovement(
    const CeimGSCommands *s, unsigned key, unsigned result)
{
    return s != NULL && key == 'D' && result == RASTAN_COMMAND_TYPING &&
           s->length == 1u && s->prefix[0] == 'D';
}

#endif
