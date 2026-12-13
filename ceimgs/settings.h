/*
 CeimGS - Persistent host preferences

 Default settings and INI serialization for input, audio and presentation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_SETTINGS_H
#define CEIMGS_SETTINGS_H
#include <stddef.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Native host preferences only; never game state or original resources. */
#define CEIMGS_SETTINGS_PATH "CeimGS.ini"

typedef struct CeimGSSettings
{
    unsigned enhanced, music, sfx, musicEnabled, autoFire, smoothCamera;
    /* WindowScale is the shared tier in all presentation modes; keep the INI key. */
    unsigned joystick, fullscreen, windowScale, maximized, tickerEnabled,
        presentationEnhanced, gameplayEnhanced, waterAnimation, joystickSwap;
} CeimGSSettings;

static inline CeimGSSettings CeimGS_SettingsDefaults(unsigned enhanced)
{
    CeimGSSettings s = {enhanced != 0u, 10u, 10u, 1u, 1u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u};

    return s;
}

static inline int CeimGS_SettingsSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

static inline void CeimGS_SettingsRead(CeimGSSettings *s, const char *text)
{
    const char *line = text;
    int section = 1;

    if (!s || !text)
        return;

    if (strncmp(text, "\xEF\xBB\xBF", 3u) == 0)
        line += 3;

    while (*line)
    {
        const char *end = strchr(line, '\n'), *p, *keyEnd, *q;
        unsigned value = 0u;
        int valid = 1;

        if (!end)
            end = line + strlen(line);

        p = line;
        while (p < end && CeimGS_SettingsSpace(*p))
            ++p;

        if (p < end && *p == '[')
        {
            q = end;

            while (q > p && CeimGS_SettingsSpace(q[-1]))
                --q;

            section = (size_t)(q - p) == sizeof("[CeimGS]") - 1u &&
                memcmp(p, "[CeimGS]", sizeof("[CeimGS]") - 1u) == 0;
        }
        else if (section && p < end && *p != ';' && *p != '#')
        {
            q = p;

            while (q < end && *q != '=')
                ++q;

            if (q < end)
            {
                keyEnd = q++;

                while (keyEnd > p && CeimGS_SettingsSpace(keyEnd[-1]))
                    --keyEnd;

                while (q < end && CeimGS_SettingsSpace(*q))
                    ++q;

                if (q == end || *q < '0' || *q > '9')
                    valid = 0;

                while (q < end && *q >= '0' && *q <= '9')
                {
                    if (value > (UINT_MAX - (unsigned)(*q - '0')) / 10u)
                        valid = 0;

                    if (valid)
                        value = value * 10u + (unsigned)(*q - '0');

                    ++q;
                }

                while (q < end && CeimGS_SettingsSpace(*q))
                    ++q;

                if (q < end && *q != ';' && *q != '#')
                    valid = 0;

                if (valid)
                {
#define RASTAN_SETTING(key,field,lo,hi) \
                    if((size_t)(keyEnd-p)==sizeof(key)-1u && memcmp(p,key,sizeof(key)-1u)==0 && value<=(hi) && ((lo)==0u || value!=0u))s->field=value
                    RASTAN_SETTING("Enhanced",enhanced,0u,1u);
                    RASTAN_SETTING("MusicVolume",music,0u,10u);
                    RASTAN_SETTING("SfxVolume",sfx,0u,10u);
                    RASTAN_SETTING("MusicEnabled",musicEnabled,0u,1u);
                    RASTAN_SETTING("AutoFire",autoFire,0u,1u);
                    RASTAN_SETTING("SmoothCamera",smoothCamera,0u,1u);
                    RASTAN_SETTING("Joystick",joystick,0u,1u);
                    RASTAN_SETTING("Fullscreen",fullscreen,0u,1u);
                    RASTAN_SETTING("WindowScale",windowScale,1u,(unsigned)INT_MAX/320u);
                    RASTAN_SETTING("Maximized",maximized,0u,1u);
                    RASTAN_SETTING("TickerEnabled",tickerEnabled,0u,1u);
                    RASTAN_SETTING("PresentationEnhanced",presentationEnhanced,0u,1u);
                    RASTAN_SETTING("GameplayEnhanced",gameplayEnhanced,0u,1u);
                    RASTAN_SETTING("WaterAnimation",waterAnimation,0u,1u);
                    RASTAN_SETTING("JoystickSwap",joystickSwap,0u,1u);
#undef RASTAN_SETTING
                }
            }
        }

        line = *end ? end + 1 : end;
    }
}

static inline int CeimGS_SettingsWrite(const CeimGSSettings *s, char *out, size_t capacity)
{
    char encoded[512];
    int n;

    if (!s || !out || capacity == 0u)
        return 0;

    n = snprintf(encoded, sizeof(encoded), "[CeimGS]\r\nEnhanced=%u\r\nMusicVolume=%u\r\nSfxVolume=%u\r\nMusicEnabled=%u\r\nAutoFire=%u\r\nSmoothCamera=%u\r\nJoystick=%u\r\nFullscreen=%u\r\nWindowScale=%u\r\nMaximized=%u\r\nTickerEnabled=%u\r\nPresentationEnhanced=%u\r\nGameplayEnhanced=%u\r\nWaterAnimation=%u\r\nJoystickSwap=%u\r\n",
        s->enhanced, s->music, s->sfx, s->musicEnabled, s->autoFire, s->smoothCamera,
        s->joystick, s->fullscreen, s->windowScale, s->maximized, s->tickerEnabled,
        s->presentationEnhanced, s->gameplayEnhanced, s->waterAnimation, s->joystickSwap);

    if (n <= 0 || (size_t)n >= sizeof(encoded) || (size_t)n >= capacity)
        return 0;

    memcpy(out, encoded, (size_t)n + 1u);

    return n;
}

/* Only a new sampled attack may be exposed in single-shot mode.
 * Keep raw held input separately for the existing death/READY release gate. */
static inline uint16_t CeimGS_AttackSample(uint16_t buttons, int singleAttack, int pressed)
{
    return (uint16_t)(singleAttack && !pressed ? buttons & 0x7FFFu : buttons);
}

#endif
