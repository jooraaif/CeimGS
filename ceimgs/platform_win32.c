/*
 CeimGS - Windows application host

 Native entry point, window management, input, timing, audio and presentation.
 See LEGAL.md for copyright and licensing information.
*/

#include "commands.h"
/* Native CeimGS production entry point: original TITLE/frontend owner.
 * No HeadlessFrameHost, frame cap, fixture start, or test-runner entry point.
 * Native lifetime/input/presentation; the original C engine owns each frame.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <mmsystem.h>

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <stdio.h>
#include <dwmapi.h>

#include "game.h"
#include "music.h"
#include "rastan_pause.h"
#include "rastan_win_keyboard_input.h"
#include "rastan_title_presenter.h"
#include "rastan_win_shr_decoder.h"
#include "fullscreen_viewport.h"
#include "caption_ticker.h"
#include "bat_timing.h"
#include "game_clock.h"
#include "presentation_clock.h"
#include "quit_menu.h"
#include "settings.h"
#include "controller_input.h"
#include "water_animation.h"
#include "dcb/rastan_dcb_runtime.h"

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002u
#endif

#ifndef CEIMGS_DOC_STEREO
#define CEIMGS_DOC_STEREO 0
#endif
/* A fixed two-channel device permits live profile changes without resetting audio. */
enum { CEIMGS_AUDIO_CHANNELS = 2u };
enum { CEIMGS_PIXEL_BYTES = 320u * 200u * 4u,
       CEIMGS_AUDIO_BUFFERS = 8u,
       CEIMGS_AUDIO_SAMPLES = 256u };
/* Fixed global cadence, independent of Ring ($45E7): Ring shortens Rastan's
 * attack recovery only; it must not accelerate enemy/rope updates or music. */
/* T.12k: timer 1 only wakes the fixed 20 Hz QPC deadline owner. */
enum { CEIMGS_FRONTEND_TICK_MS = 34u };

/* Native process/window lifetime owner. Keep input, user preferences,
 * presentation, audio and diagnostic sinks here. CeimGSGame remains the
 * authority for session and gameplay state. */
typedef struct CeimGSApp {
    CeimGSGame game;
    uint8_t bgra[CEIMGS_PIXEL_BYTES];
    uint8_t presentationE1[65536];
    ULONGLONG lastGameplayMs;
    CeimGSGameClock gameClock;
    int gameClockBusy;
    BITMAPINFO bitmap;
    uint32_t keys, resumeReleaseMask, resumeJoystickMask;
    uint32_t joystickPreviousButtons;
    UINT joystickPreviousId;
    int joystickConnected, joystickSuppressEdges, joystickSwap;
    int running;
    CeimGSCommands commands;
    CeimGSHostPause pause;
    int quitToWindows, audioEnhanced;
    int autoFire, settingsWritable, startFullscreen;
    unsigned selectedScale, windowedMaximized;
    unsigned soundRow, musicLevel, sfxLevel;
    ULONGLONG noticeUntil;
    CeimGSHostPanel noticePanel;
    int tickerEnabled;
    int smoothCamera;
    int presentationEnhanced, waterAnimation;
    HANDLE presentationTimer;
    /* Independent visual deadline grid; never used to advance gameClock. */
    CeimGSPresentationClock presentationClock;
    int musicEnabled;
    int fullscreen;
    LONG_PTR windowedStyle;
    WINDOWPLACEMENT windowedPlacement;
    ULONGLONG frontendLastMs;
    HWAVEOUT audio;
    WAVEHDR audioHeaders[CEIMGS_AUDIO_BUFFERS];
    int16_t audioSamples[CEIMGS_AUDIO_BUFFERS][CEIMGS_AUDIO_SAMPLES*CEIMGS_AUDIO_CHANNELS];
    CeimGSMusic music;
    unsigned musicRespawns, loggedStallWaves;
    CeimGSBatTiming batTiming;
    /* Optional development overlay/log; off unless explicitly requested. */
    int batTimingEnabled;
    int hostTraceEnabled; /* Opt-in routine caption/progression diagnostics. */
    unsigned commandSoundPending;
    uint32_t loggedProgressState;
    ULONGLONG gameplayStartedMs, silentAudioMs;
    unsigned silentAudioRemainder;
    FILE *encounterTrace;
    unsigned encounterTraceCalls;
    FILE *warriorTrace;
    unsigned warriorTraceRows;

    /* Presentation paint count vs original-game update count. */
    ULONGLONG captionSampleStartMs, captionEpochMs;
    LARGE_INTEGER captionEpochCounter, captionFrequency;
    int captionReady, captionActive, adjustingWindowSize, windowSizing;
    size_t captionNativeCapacity;
    wchar_t captionNativeSpacer;
    unsigned captionNativeEdges[CEIMGS_TICKER_CHARS + 1u];
    wchar_t captionCrawl[CEIMGS_TICKER_CHARS + 1u];
    int captionInput, captionConnected, captionScale, captionWidth, captionHeight;
    unsigned captionNativeSpacerPixels;
    wchar_t captionLastText[CEIMGS_NATIVE_CAPACITY];
    unsigned captionPresentCount, captionGameplayCount;
    unsigned captionPresentationFps, captionGameplayUps;
} CeimGSApp;


static FILE* open_log_append(const char* path)
{
#ifdef _MSC_VER
    FILE* file = NULL;
    if (fopen_s(&file, path, "a") != 0)
        return NULL;
    return file;
#else
    return fopen(path, "a");
#endif
}


typedef struct CeimGSJoystickSample {
    uint32_t keys, buttons;
    UINT id;
    int connected;
} CeimGSJoystickSample;

/* Native WinMM input: first available controller, calibrated axes and POV.
 * Retain raw button bits so even unmapped buttons can select the device. */
static CeimGSJoystickSample joystick_sample(int swap)
{
    CeimGSJoystickSample sample = {0};
    UINT count = joyGetNumDevs();
    for (UINT id = 0u; id < count && id < 16u; ++id)
    {
        JOYINFOEX info;
        JOYCAPSW caps;
        uint32_t keys = 0u;
        memset(&info, 0, sizeof(info));
        info.dwSize = sizeof(info);
        info.dwFlags = JOY_RETURNALL | JOY_RETURNPOVCTS;
        if (joyGetPosEx(id, &info) != JOYERR_NOERROR || joyGetDevCapsW(id, &caps, sizeof(caps)) != JOYERR_NOERROR)
            continue;
        if (info.dwXpos < caps.wXmin + (caps.wXmax - caps.wXmin) / 4u)
            keys |= RASTAN_WIN_KEY_LEFT;
        if (info.dwXpos > caps.wXmax - (caps.wXmax - caps.wXmin) / 4u)
            keys |= RASTAN_WIN_KEY_RIGHT;
        if (info.dwYpos < caps.wYmin + (caps.wYmax - caps.wYmin) / 4u)
            keys |= RASTAN_WIN_KEY_UP;
        if (info.dwYpos > caps.wYmax - (caps.wYmax - caps.wYmin) / 4u)
            keys |= RASTAN_WIN_KEY_DOWN;
        if (info.dwPOV != JOY_POVCENTERED)
        {
            if (info.dwPOV >= 31500u || info.dwPOV <= 4500u)
                keys |= RASTAN_WIN_KEY_UP;
            if (info.dwPOV >= 4500u && info.dwPOV <= 13500u)
                keys |= RASTAN_WIN_KEY_RIGHT;
            if (info.dwPOV >= 13500u && info.dwPOV <= 22500u)
                keys |= RASTAN_WIN_KEY_DOWN;
            if (info.dwPOV >= 22500u && info.dwPOV <= 31500u)
                keys |= RASTAN_WIN_KEY_LEFT;
        }
        const uint32_t mapped = CeimGS_PadGameplayButtons(info.dwButtons, swap);
        if (mapped & CEIMGS_PAD_JUMP)
            keys |= RASTAN_WIN_KEY_ACTION;
        if (mapped & CEIMGS_PAD_ATTACK)
            keys |= RASTAN_WIN_KEY_ATTACK;
        sample.keys = keys;
        sample.buttons = info.dwButtons;
        sample.id = id;
        sample.connected = 1;
        break;
    }
    return sample;
}

static uint32_t joystick_keys(const CeimGSApp *app)
{
    return joystick_sample(app->joystickSwap).keys;
}

/* T.03 optional operator trace. Never sample RNG by advancing it, invoke
 * an actor, or change the admitted population. Only inspect live state.
 * T.12j: retain 2A/3B/4A and add 2B/2C, up to 24000 actual
 * GameFrameElapsed calls before/after each. */
static int encounter_trace_phase(unsigned phase)
{
    return phase == 3u || phase == 4u || phase == 5u || phase == 7u || phase == 9u;
}

static void start_encounter_trace(HWND hwnd, CeimGSApp *app)
{
    wchar_t flag[2] = {0};
    if (GetEnvironmentVariableW(L"CEIMGS_TRACE_ENCOUNTERS", flag, 2u) != 1u || flag[0] != L'1')
        return;
    app->encounterTrace = open_log_append("CeimGS-encounters-T12j.txt");
    if (app->encounterTrace == NULL)
    {
        MessageBoxW(hwnd, L"Cannot open CeimGS-encounters-T12j.txt.",
                    CEIMGS_APP_TITLE L" encounter trace", MB_OK | MB_ICONWARNING);
        return;
    }
    fprintf(app->encounterTrace, "BEGIN T12j ms=%llu limit=24000 phases=3,4,5,7,9\n",
            (unsigned long long)GetTickCount64());
}

static void close_encounter_trace(CeimGSApp *app)
{
    if (app->encounterTrace != NULL)
    {
        fprintf(app->encounterTrace, "END T12j calls=%u\n", app->encounterTraceCalls);
        fclose(app->encounterTrace);
        app->encounterTrace = NULL;
    }
}

/* Separate T.14a trace; do not broaden or rename the legacy encounter log. */
enum { CEIMGS_WARRIOR_TRACE_LIMIT = 60000u };
static void close_warrior_trace(CeimGSApp *app)
{
    if (app->warriorTrace != NULL)
    {
        fprintf(app->warriorTrace, "END T14a rows=%u\n", app->warriorTraceRows);
        fclose(app->warriorTrace);
        app->warriorTrace = NULL;
    }
}

static void start_warrior_trace(HWND hwnd, CeimGSApp *app)
{
    wchar_t flag[2] = {0};
    if (GetEnvironmentVariableW(L"CEIMGS_TRACE_TERRAIN", flag, 2u) != 1u || flag[0] != L'1')
        return;
    app->warriorTrace = open_log_append("CeimGS-terrain-T14a.txt");
    if (app->warriorTrace == NULL)
    {
        MessageBoxW(hwnd, L"Cannot open CeimGS-terrain-T14a.txt.",
                    CEIMGS_APP_TITLE L" terrain trace", MB_OK | MB_ICONWARNING);
        return;
    }
    fprintf(app->warriorTrace, "BEGIN T14a ms=%llu limit=%u phase=0\n",
            (unsigned long long)GetTickCount64(), (unsigned)CEIMGS_WARRIOR_TRACE_LIMIT);
}

static void warrior_trace_view(FILE *f, const char *label, const RastanDcbView *v)
{
    fprintf(f, " %s=%04x,%04x,%04x,%04x,%04x,%04x,%04x,%04x,%04x,%04x,%04x,%04x,%04x,%04x",
        label, (unsigned)v->type, (unsigned)(uint16_t)v->x, (unsigned)(uint16_t)v->y,
        (unsigned)v->action1, (unsigned)v->action2, (unsigned)v->step1, (unsigned)v->step2,
        (unsigned)v->face, (unsigned)v->xtra1, (unsigned)v->xtra2, (unsigned)v->xtra3,
        (unsigned)v->xtra4, (unsigned)v->life, (unsigned)v->timer);
}

static void trace_warrior_terrain(const CeimGSWarriorTerrainTrace *s, void *user)
{
    CeimGSApp *app = user;
    FILE *f = app->warriorTrace;
    if (f == NULL)
        return;
    ++app->warriorTraceRows;
    fprintf(f, "row=%u phase=%u frame=%u respawns=%u keys=%08lx dcb=%04x selector=%04x camera=%04x,%04x result=%u draw=%u,%04x,%04x",
        app->warriorTraceRows, s->phase, s->frame, s->respawns, (unsigned long)s->keys,
        (unsigned)s->dcb, (unsigned)s->selector, (unsigned)s->cameraX, (unsigned)s->cameraY,
        s->result, s->drew, (unsigned)s->drawLower, (unsigned)s->drawUpper);
    warrior_trace_view(f, "before", &s->before);
    warrior_trace_view(f, "motion", &s->motion);
    warrior_trace_view(f, "after", &s->after);
    warrior_trace_view(f, "player", &s->player);
    fprintf(f, " overflow=%u,%u probes=", s->readOverflow, s->probeOverflow);
    for (unsigned i = 0u; i < s->probeCount; ++i)
    {
        const RastanTerrainProbeSetup *p = &s->probes[i].setup;
        fprintf(f, "%04x:%04x:%04x:%04x:%04x:%04x:%04x:%04x:%04x:%04x:%d:%u:%u;",
            (unsigned)s->probes[i].routine, (unsigned)(uint16_t)p->anchorX, (unsigned)(uint16_t)p->anchorY,
            (unsigned)(uint16_t)p->raw50, (unsigned)(uint16_t)p->raw52,
            (unsigned)(uint16_t)p->raw54, (unsigned)(uint16_t)p->raw56,
            (unsigned)(uint16_t)s->probes[i].xShift, (unsigned)(uint16_t)s->probes[i].yShift,
            (unsigned)s->probes[i].word, s->probes[i].carry,
            s->probes[i].readFirst, s->probes[i].readEnd);
    }
    fputs(" reads=", f);
    for (unsigned i = 0u; i < s->readCount; ++i)
        fprintf(f, "%06lx:%04x;", (unsigned long)s->reads[i].address, (unsigned)s->reads[i].word);
    fputc('\n', f);
    if (ferror(f) || app->warriorTraceRows >= CEIMGS_WARRIOR_TRACE_LIMIT)
        close_warrior_trace(app);
}

/* Every row describes one live snapshot. Counters such as lastFixedCallback
 * and encountersSpawned are cumulative/sticky; compare adjacent rows. */
static void trace_encounter_snapshot(CeimGSApp *app, const char *edge,
                                     uint32_t keys, unsigned elapsedMs)
{
    const CeimGSPlay *p = app->game.play;
    FILE *f = app->encounterTrace;
    unsigned high, live = 0u;
    if (f == NULL || p == NULL || p->session == NULL)
        return;
    high = Rastan_DcbHighWaterCount();
    fprintf(f,
        "call=%u edge=%s ms=%llu elapsed=%u keys=%08lx phase=%u frame=%u respawns=%u wait=%u "
        "player=%04x,%04x hp=%u weapon=%04x lives=%u camera=%04x,%04x "
        "cooldown=%04x raw68=%04x raw6c=%u high=%u gate6c=%u "
        "encounters=%u kills=%u pickups=%u fixed=%04x,%04x "
        "stall=%u,%u,%u,%u,%04x waves=%u wave_attempts=%u wave_spawned=%u "
        "seed=%04x,%04x,%04x rng=%04x,%04x,%04x",
        app->encounterTraceCalls, edge, (unsigned long long)GetTickCount64(), elapsedMs,
        (unsigned long)keys, (unsigned)p->session->newGame.phaseIndex,
        (unsigned)p->engine.frameCounter, p->respawns, (unsigned)p->respawnWait,
        (unsigned)p->player.posX, (unsigned)p->player.posY, (unsigned)p->player.life,
        (unsigned)p->player.weaponSelector, (unsigned)p->engine.reserveLives,
        (unsigned)p->camera.virtualX, (unsigned)p->camera.virtualY,
        (unsigned)p->encounterState.encounterCooldown, (unsigned)p->encounterState.dp68,
        (unsigned)Rastan_DcbRawCounter6C(), high, (unsigned)p->encounterFrame.activeDcbCount,
        p->encountersSpawned, p->enemyKills, p->weaponsCollected,
        (unsigned)p->lastFixedRecord, (unsigned)p->lastFixedCallback,
        (unsigned)p->engine.dpB4, (unsigned)p->engine.dpB6, (unsigned)p->engine.dpB8,
        (unsigned)p->engine.dpBA, (unsigned)p->engine.dpBC, p->stallWaves,
        (unsigned)p->pestResult.spawnAttempts, (unsigned)p->pestResult.spawned,
        (unsigned)p->session->clock.mmss, (unsigned)p->session->clock.yyhh,
        (unsigned)p->session->clock.mmdd, (unsigned)p->session->rng.cursorX,
        (unsigned)p->session->rng.cursorY, (unsigned)p->session->rng.lastWord);
    for (unsigned i = 0u; i < RASTAN_RNG_WORD_COUNT; ++i)
        fprintf(f, ",%04x", (unsigned)p->session->rng.word[i]);
    fprintf(f, " playerState=%04x,%04x,%04x,%04x,%04x"
        " dropRolls=%u lastDrop=%04x,%04x lastEncounter=%04x,%04x,%04x,%04x",
        (unsigned)p->player.action1, (unsigned)p->player.action2,
        (unsigned)p->player.step1, (unsigned)p->player.step2, (unsigned)p->player.face,
        p->randomDropRolls, (unsigned)p->lastRandomDropWord, (unsigned)p->lastRandomDropSource,
        (unsigned)p->lastEncounterClass, (unsigned)p->lastEncounterSlot,
        (unsigned)p->lastEncounterX, (unsigned)p->lastEncounterY);
    fputs(" dropSelected=", f);
    for (unsigned i = 0u; i < 32u; ++i)
        fprintf(f, "%s%u", i ? "," : "", p->randomDropSelected[i]);
    fputs(" dropAllocated=", f);
    for (unsigned i = 0u; i < 32u; ++i)
        fprintf(f, "%s%u", i ? "," : "", p->randomDropAllocated[i]);
    fputs(" encounterClasses=", f);
    for (unsigned i = 1u; i <= 12u; ++i)
        fprintf(f, "%s%u", i > 1u ? "," : "", p->encounterClassAllocated[i]);
    fputs(" dcb=", f);
    /* Physical DCB store has 60 slots. A corrupt high-water value must not
     * cause this read-only diagnostic to iterate past the real store. */
    for (unsigned slot = 0u; slot < high && slot < 60u; ++slot)
    {
        RastanDcbView v = Rastan_DcbRead((RastanDcbIndex)(slot * 2u));
        if ((int16_t)v.type < 0)
            continue;
        ++live;
        fprintf(f, "%u:%04x:%04x:%04x:%04x:%04x:%04x:%04x;",
                slot, (unsigned)v.type, (unsigned)(uint16_t)v.x, (unsigned)(uint16_t)v.y,
                (unsigned)v.action1, (unsigned)v.action2, (unsigned)v.step1, (unsigned)v.step2);
    }
    fprintf(f, " live=%u error=%u encounterResult=%d", live, p->error,
        p->report.encounterInvoked ? (int)p->report.encounterResult : -1);
    /* Fortress actor retention/HP/rope state: keep original dcb= format
     * intact, publish additional fields after its original end markers. */
    if (encounter_trace_phase(p->session->newGame.phaseIndex))
    {
        fputs(" dcbAux=", f);
        for (unsigned slot = 0u; slot < high && slot < 60u; ++slot)
        {
            RastanDcbView v = Rastan_DcbRead((RastanDcbIndex)(slot * 2u));
            if ((int16_t)v.type < 0)
                continue;
            fprintf(f, "%u:%04x:%04x:%04x:%04x:%04x:%04x:%04x:%04x:%04x;",
                slot, (unsigned)v.life, (unsigned)v.timer, (unsigned)v.priority,
                (unsigned)v.face, (unsigned)v.xtra1, (unsigned)v.xtra2,
                (unsigned)v.xtra3, (unsigned)v.xtra4, (unsigned)v.xtra5);
        }
    }
    fputc('\n', f);
    if (ferror(f))
        close_encounter_trace(app);
}

/* Measure the existing anti-stall owner without writing engine state. */
static int bat_timing_active(const CeimGSApp *app)
{
    const CeimGSPlay *p = app->game.play;
    unsigned phase;
    if (!app->running || app->game.demoActive || app->game.sessionEnded ||
        app->game.paused || app->pause.quit || app->pause.settings ||
        app->game.readyMsRemaining || p == NULL || app->game.session == NULL)
        return 0;
    phase = app->game.session->newGame.phaseIndex;
    return phase < 12u && phase % 3u != 2u && p->player.life != 0u &&
        !p->respawnWait && !p->roundIntroPending && !p->roundIntroActive &&
        !p->continueState.active && p->outro == NULL &&
        !p->gameOverPending && !p->gameCompletePending;
}

static uint64_t ticker_elapsed_us(const CeimGSApp *app);

static void sample_bat_timing(CeimGSApp *app, uint64_t nowUs)
{
    const CeimGSPlay *p = app->game.play;
    if (!bat_timing_active(app))
    {
        CeimGS_BatTimingInterrupt(&app->batTiming);
        return;
    }
    CeimGS_BatTimingSample(&app->batTiming, nowUs / 1000u,
        app->game.session->newGame.phaseIndex, p->respawns,
        p->stallWaves, p->engine.dpB4);
}

/* Temporary diagnostic in the actual game viewport, not the native caption.
 * Stock GDI font and saved DC; original SHR/BGRA pages remain unchanged. */
static void paint_bat_timing(HDC dc, const CeimGSApp *app,
    int x, int y, int width, int height)
{
    wchar_t label[96];
    int count, saved;
    if (!bat_timing_active(app) || !app->batTiming.initialized)
        return;
    count = CeimGS_BatTimingFormat(&app->batTiming, label, 96u);
    if (count <= 0)
        return;
    saved = SaveDC(dc);
    if (saved == 0)
        return;
    (void)IntersectClipRect(dc, x, y, x + width, y + height);
    (void)SelectObject(dc, GetStockObject(SYSTEM_FIXED_FONT));
    (void)SetTextAlign(dc, TA_LEFT | TA_TOP | TA_NOUPDATECP);
    (void)SetBkMode(dc, OPAQUE);
    (void)SetBkColor(dc, RGB(0, 0, 0));
    (void)SetTextColor(dc, RGB(255, 224, 128));
    (void)TextOutW(dc, x + 4, y + 4, label, count);
    (void)RestoreDC(dc, saved);
}

static void log_bat_wave(CeimGSApp *app)
{
    CeimGSPlay *p = app->game.play;
    FILE *file;
    if (p->stallWaves == app->loggedStallWaves || app->game.demoActive)
        return;
    app->loggedStallWaves = p->stallWaves;
    file = open_log_append("CeimGS-bat-timing.txt");
    if (file != NULL)
    {
        fprintf(file, "elapsed_ms=%llu phase=%u frame=%u wave=%u next_delay_updates=%u progress=%u playerX=%u referenceX=%u local_wave=%u interval_valid=%d interval_ms=%llu simulation_tick_ms=%u wake_ms=%u clock_rebases=%u qpc=%d\n",
            (unsigned long long)(GetTickCount64()-app->gameplayStartedMs),
            app->game.session->newGame.phaseIndex, p->engine.frameCounter, p->stallWaves,
            p->engine.dpB8, p->engine.dpB6, p->player.posX, p->engine.dpBC,
            app->batTiming.waveNumber, app->batTiming.lastValid,
            (unsigned long long)app->batTiming.lastMs, (unsigned)CEIMGS_GAME_TICK_MS,
             (unsigned)CEIMGS_GAME_WAKE_MS, app->gameClock.rebases, app->captionFrequency.QuadPart > 0);
        fclose(file);
    }
}

/* Bounded operator evidence for boss -> story -> frontend transitions.
 * Log state changes only; the platform never advances actors or timers here. */
static void log_progress(CeimGSApp *app)
{
    CeimGSPlay *p = app->game.play;
    if (p == NULL || app->game.demoActive)
        return;
    unsigned phase = app->game.session->newGame.phaseIndex;
    uint32_t state = phase + 1u + (p->roundIntroPending ? 0x100u : 0u)+
        (p->roundIntroActive ? 0x200u : 0u)+(p->gameCompletePending ? 0x400u : 0u)+
        (app->game.sessionEnded ? 0x800u : 0u)+(p->outro != NULL ? (CeimGS_OutroStage(p->outro)+1u) * 0x4000u : 0u)+
        (phase == 11u && p->dragon.action1 == RAST_DRAGON_DEATH ? 0x1000u : 0u);
    if (state == app->loggedProgressState)
        return;
    app->loggedProgressState = state;
    FILE *file = open_log_append("CeimGS-progression.txt");
    if (file != NULL)
    {
        fprintf(file, "ms=%llu phase=%u frame=%u hp=%u dragon_hp=%u dragon_action=%u death_dcb=%u story_pending=%u story_active=%u complete=%u frontend=%u outro_stage=%u credit_scroll=%u music_cursor=%04x respawns=%u error=%u address=%06x\n",
            (unsigned long long)GetTickCount64(), phase, p->engine.frameCounter,
            p->player.life, p->dragon.health, p->dragon.action1, p->dragonScheduler.deathDcb,
            p->roundIntroPending, p->roundIntroActive, p->gameCompletePending,
            app->game.sessionEnded, CeimGS_OutroStage(p->outro), CeimGS_OutroCreditScroll(p->outro),
            app->game.session->audioSequenceCursor, p->respawns, p->error, p->errorAddress);
        fclose(file);
    }
}

/* Report a one-second PCM window; keep last accepted request metadata
 * across windows. File I/O stays in the Windows host, not the DOC model. */
static void flush_stereo_meter(CeimGSApp *app)
{
    CeimGSDocStereoMeter *meter = &app->music.stereoMeter;
    unsigned g;
    FILE *f;
    if (!app->music.docStereoTrace || meter->frames == 0u)
        return;
    f = open_log_append("CeimGS-audio-stereo.txt");
    if (f == NULL)
        return;
    fprintf(f, "ms=%llu frames=%llu nonlinear=%d music_level=%u mute=%d error=%u\n",
        (unsigned long long)GetTickCount64(), (unsigned long long)meter->frames,
        app->music.docVolumeResponse, (unsigned)app->music.docMusicStartVolume,
        app->music.musicMuted, app->music.error);
    fprintf(f, "  output_peak_pcm=%u overload_frames_total=%llu limiter_gain_q16=%u\n",
        (unsigned)app->music.outputLimiter.peakPcm,
        (unsigned long long)app->music.outputLimiter.overloadFrames,
        (unsigned)app->music.outputLimiter.gainQ16);
    for (g = 0u; g < 7u; ++g)
    {
        if (g == 0u)
            fprintf(f, "  music");
        else
            fprintf(f, "  slot=%u kind=%u A=%04X X(Llo/Rhi)=%04X accepted=%u",
            g - 1u, (unsigned)meter->lastKind[g - 1u], (unsigned)meter->lastA[g - 1u],
            (unsigned)meter->lastLevels[g - 1u], meter->requests[g - 1u]);
        fprintf(f, " abs_L=%llu abs_R=%llu unequal_frames=%llu\n",
            (unsigned long long)meter->absMix[g][0],
            (unsigned long long)meter->absMix[g][1],
            (unsigned long long)meter->unequalFrames[g]);
    }
    fclose(f);
    meter->frames = 0u;
    memset(meter->absMix, 0, sizeof(meter->absMix));
    memset(meter->unequalFrames, 0, sizeof(meter->unequalFrames));
    memset(meter->requests, 0, sizeof(meter->requests));
}

static void stop_music(CeimGSApp *app)
{
    unsigned i;
    flush_stereo_meter(app);
    if (app->game.session != NULL)
    {
        app->game.session->waveSound = NULL;
        app->game.session->sampledSound = NULL;
        app->game.session->audioServices = NULL;
        app->game.session->waveSoundUser = NULL;
    }
    if (app->audio == NULL)
        return;
    (void)waveOutReset(app->audio);
    for (i = 0u; i < CEIMGS_AUDIO_BUFFERS; ++i)
        (void)waveOutUnprepareHeader(app->audio, &app->audioHeaders[i], sizeof(WAVEHDR));
    (void)waveOutClose(app->audio);
    app->audio = NULL;
}

static void update_music_mute(CeimGSApp *app)
{
    int continuePrompt = app->running && app->game.play != NULL &&
        app->game.play->continueState.active;
    /* Mute sequenced level music during CONTINUE; SFX voices remain active. */
    CeimGS_MusicSetMixMode(&app->music, app->musicEnabled, continuePrompt);
}
/* Keep WinMM frame count, buffer bytes and output layout in one host path. */
static void render_audio_buffer(CeimGSApp *app, unsigned i)
{
    CeimGS_MusicRenderProfileLevels(&app->music, app->audioSamples[i], CEIMGS_AUDIO_SAMPLES,
        app->audioEnhanced != 0, app->musicLevel, app->sfxLevel);
    if (app->music.stereoMeter.frames >= CEIMGS_AUDIO_RATE)
        flush_stereo_meter(app);
}

static void start_music(HWND hwnd, CeimGSApp *app)
{
    WAVEFORMATEX format;
    MMRESULT result;
    unsigned i;
    stop_music(app);
    memset(&format, 0, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = (WORD)CEIMGS_AUDIO_CHANNELS;
    format.nSamplesPerSec = CEIMGS_AUDIO_RATE;
    format.wBitsPerSample = 16;
    format.nBlockAlign = (WORD)(2u*CEIMGS_AUDIO_CHANNELS);
    format.nAvgBytesPerSec = CEIMGS_AUDIO_RATE*format.nBlockAlign;
    if (app->running)
    {
        CeimGS_MusicInit(&app->music, app->game.session);
        app->musicRespawns = app->game.play->respawns;
    }
    else
        CeimGS_MusicInitFrontend(&app->music, app->game.resources,
        app->game.attract.scene == RASTAN_ATTRACT_GAME_OVER ? 0x1100u : 0x0E00u);
    app->silentAudioMs = GetTickCount64();
    app->silentAudioRemainder = 0u;
    result = waveOutOpen(&app->audio, WAVE_MAPPER, &format, 0u, 0u, CALLBACK_NULL);
    if (result != MMSYSERR_NOERROR)
    {
        wchar_t error[256];
        app->audio = NULL;
        app->musicEnabled = 0;
        (void)waveOutGetErrorTextW(result, error, 256u);
        MessageBoxW(hwnd, error, CEIMGS_APP_TITLE L" - experimental music output", MB_OK | MB_ICONERROR);
        return;
    }
    update_music_mute(app);
    if (app->commandSoundPending)
    {
        CeimGS_MusicCommandFeedback(&app->music);
        app->commandSoundPending = 0u;
    }
    for (i = 0u; i < CEIMGS_AUDIO_BUFFERS; ++i)
    {
        WAVEHDR *header = &app->audioHeaders[i];
        memset(header, 0, sizeof(*header));
        header->lpData = (LPSTR)app->audioSamples[i];
        header->dwBufferLength = sizeof(app->audioSamples[i]);
        if (waveOutPrepareHeader(app->audio, header, sizeof(*header)) != MMSYSERR_NOERROR)
        {
            stop_music(app);
            app->musicEnabled = 0;
            MessageBoxW(hwnd, L"Could not prepare audio buffers.", CEIMGS_APP_TITLE L" music", MB_OK | MB_ICONERROR);
            return;
        }
        render_audio_buffer(app, i);
        if (waveOutWrite(app->audio, header, sizeof(*header)) != MMSYSERR_NOERROR)
        {
            stop_music(app);
            app->musicEnabled = 0;
            MessageBoxW(hwnd, L"Could not queue audio.", CEIMGS_APP_TITLE L" music", MB_OK | MB_ICONERROR);
            return;
        }
    }
}

static void pump_music(HWND hwnd, CeimGSApp *app)
{
    unsigned i;
    if (app->game.paused)
    {
        app->silentAudioMs = GetTickCount64();
        return;
    }
    update_music_mute(app);
    if (app->running && app->game.play->roundIntroActive &&
       (app->audio == NULL || (app->musicRespawns == app->game.play->respawns && app->music.sequence.state74 < 0)))
        app->game.play->roundIntroAudioDone = 1;
    if (app->running && app->musicRespawns != app->game.play->respawns)
    {
        start_music(hwnd, app);
        return;
    }
    if (app->audio == NULL)
    {
        /* Muting or an unavailable device must not bypass the original
         * music-cursor-controlled END scenes. Advance the same sequencer
         * against the sample clock while discarding PCM. */
        ULONGLONG now = GetTickCount64();
        if (app->running && app->game.play->outro != NULL && !app->music.error)
        {
            ULONGLONG samples = (now - app->silentAudioMs)*CEIMGS_AUDIO_RATE + app->silentAudioRemainder;
            app->silentAudioRemainder = (unsigned)(samples % 1000u);
            samples /= 1000u;
            int16_t discard[256];
            while (samples > 0u)
            {
                unsigned count = samples > 256u ? 256u : (unsigned)samples;
                CeimGS_MusicRender(&app->music, discard, count);
                samples -= count;
            }
        }
        app->silentAudioMs = now;
        return;
    }
    app->silentAudioMs = GetTickCount64();
    for (i = 0u; i < CEIMGS_AUDIO_BUFFERS; ++i)
        if (app->audioHeaders[i].dwFlags & WHDR_DONE)
        {
        render_audio_buffer(app, i);
        if (app->music.error || waveOutWrite(app->audio, &app->audioHeaders[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR)
        {
            stop_music(app);
            app->musicEnabled = 0;
            MessageBoxW(hwnd, L"Original music output stopped; gameplay can continue.", CEIMGS_APP_TITLE L" music", MB_OK | MB_ICONERROR);
            return;
        }
    }
}

typedef struct ResourceDirectory {
    wchar_t root[32768]; /* stable for all later level loads and high-score writes */
    DWORD lastError;
} ResourceDirectory;

/* Shared host file service for exact original high scores and native INI.
 * Replace via a flushed temporary file; failed writes retain the old file. */
static int save_game_file(const char *relative, const uint8_t *data,
                               size_t size, void *user)
{
    ResourceDirectory *directory = (ResourceDirectory *)user;
    wchar_t path[32768], temporary[32768];
    size_t rootLength, relativeLength, pathLength, i;
    HANDLE file;
    DWORD written = 0u;
    int ok;
    if (directory == NULL || relative == NULL || data == NULL || size == 0u ||
        size > UINT32_MAX) return 0;
    directory->lastError = ERROR_SUCCESS;
    rootLength = wcslen(directory->root);
    relativeLength = strlen(relative);
    if (rootLength + relativeLength + 6u > sizeof(path) / sizeof(path[0]))
    {
        directory->lastError = ERROR_FILENAME_EXCED_RANGE;
        return 0;
    }
    memcpy(path, directory->root, rootLength*sizeof(wchar_t));
    path[rootLength++] = L'\\';
    for (i = 0u; i < relativeLength; ++i)
        path[rootLength + i] = relative[i] == '/' ? L'\\' : (wchar_t)(unsigned char)relative[i];
    pathLength = rootLength + relativeLength;
    path[pathLength] = L'\0';
    memcpy(temporary, path, (pathLength + 1u)*sizeof(wchar_t));
    memcpy(temporary + pathLength, L".tmp", 5u*sizeof(wchar_t));
    file = CreateFileW(temporary, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        directory->lastError = GetLastError();
        return 0;
    }
    ok = WriteFile(file, data, (DWORD)size, &written, NULL) != 0 && written == (DWORD)size;
    if (ok)
        ok = FlushFileBuffers(file) != 0;
    if (!ok)
        directory->lastError = GetLastError();
    if (!CloseHandle(file) && ok)
    {
        ok = 0;
        directory->lastError = GetLastError();
    }
    if (ok)
        ok = MoveFileExW(temporary, path,
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok)
    {
        if (directory->lastError == ERROR_SUCCESS)
            directory->lastError = GetLastError();
        (void)DeleteFileW(temporary);
    }
    return ok;
}

static int load_resource_file(const char *relative, uint8_t *out, size_t capacity,
                              size_t *size, void *user)
{
    ResourceDirectory *directory = (ResourceDirectory *)user;
    wchar_t path[32768];
    size_t rootLength = wcslen(directory->root), i, relativeLength = strlen(relative);
    HANDLE file;
    LARGE_INTEGER length;
    DWORD readBytes = 0u;
    int ok;
    *size = 0u;
    directory->lastError = ERROR_SUCCESS;
    if (rootLength + relativeLength + 2u > sizeof(path) / sizeof(path[0]))
    {
        directory->lastError = ERROR_FILENAME_EXCED_RANGE;
        return 0;
    }
    memcpy(path, directory->root, rootLength*sizeof(wchar_t));
    path[rootLength++] = L'\\';
    for (i = 0u; i < relativeLength; ++i)
        path[rootLength + i] = relative[i] == '/' ? L'\\' : (wchar_t)(unsigned char)relative[i];
    path[rootLength + relativeLength] = L'\0';
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                     FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        directory->lastError = GetLastError();
        return 0;
    }
    ok = GetFileSizeEx(file, &length) != 0;
    if (ok && (length.QuadPart < 0 || (ULONGLONG)length.QuadPart > capacity ||
        (length.QuadPart == 0 && strcmp(relative, CEIMGS_HIGHSCORE_PATH) != 0))) {
        /* Optional score-file reads publish an oversized length for INVALID
         * reporting. Empty readable score files reach its length validator. */
        if (length.QuadPart > 0)
            *size = (size_t)length.QuadPart;
        directory->lastError = ERROR_BAD_LENGTH;
        ok = 0;
    }
    if (ok)
        ok = ReadFile(file, out, (DWORD)length.QuadPart, &readBytes, NULL) != 0 &&
               (LONGLONG)readBytes == length.QuadPart;
    if (!ok && directory->lastError == ERROR_SUCCESS)
        directory->lastError = GetLastError();
    CloseHandle(file);
    if (ok)
        *size = (size_t)readBytes;
    return ok;
}

static void load_settings(CeimGSApp *app, ResourceDirectory *directory)
{
    char text[4096];
    size_t size = 0u;
    CeimGSSettings s = CeimGS_SettingsDefaults(CEIMGS_DOC_STEREO);
    app->settingsWritable = 1;
    if (load_resource_file(CEIMGS_SETTINGS_PATH, (uint8_t *)text, sizeof(text)-1u, &size, directory))
    {
        text[size] = '\0';
        CeimGS_SettingsRead(&s, text);
    }
    else if (directory->lastError != ERROR_FILE_NOT_FOUND && directory->lastError != ERROR_PATH_NOT_FOUND)
    {
        app->settingsWritable = 0;
        MessageBoxW(NULL, L"Could not read CeimGS.ini. Defaults will be used; the existing file will not be overwritten.",
            CEIMGS_APP_TITLE L" - settings", MB_OK | MB_ICONWARNING);
    }
    app->audioEnhanced = (int)s.enhanced;
    app->musicLevel = s.music;
    app->sfxLevel = s.sfx;
    app->musicEnabled = (int)s.musicEnabled;
    app->autoFire = (int)s.autoFire;
    app->smoothCamera = (int)s.smoothCamera;
    app->game.frontend.inputDeviceOffset = s.joystick ? RAST_FRONTEND_INPUT_JOYSTICK : RAST_FRONTEND_INPUT_KEYBOARD;
    app->selectedScale = s.windowScale;
    app->windowedMaximized = s.maximized;
    app->tickerEnabled = (int)s.tickerEnabled;
    app->presentationEnhanced = (int)s.presentationEnhanced;
    app->waterAnimation = (int)s.waterAnimation;
    app->joystickSwap = (int)s.joystickSwap;
    CeimGS_GameSetGameplayEnhanced(&app->game, s.gameplayEnhanced);
    /* Startup fullscreen is applied through the normal toggle after HWND creation. */
    app->fullscreen = 0;
    app->startFullscreen = (int)s.fullscreen;
}

static void save_settings(const CeimGSApp *app, ResourceDirectory *directory)
{
    char text[512];
    int length;
    CeimGSSettings s;
    if (!app->settingsWritable)
        return;
    s.enhanced = (unsigned)(app->audioEnhanced != 0);
    s.music = app->musicLevel;
    s.sfx = app->sfxLevel;
    s.musicEnabled = (unsigned)(app->musicEnabled != 0);
    s.autoFire = (unsigned)(app->autoFire != 0);
    s.smoothCamera = (unsigned)(app->smoothCamera != 0);
    s.joystick = (unsigned)(app->game.frontend.inputDeviceOffset == RAST_FRONTEND_INPUT_JOYSTICK);
    s.fullscreen = (unsigned)(app->fullscreen != 0);
    s.windowScale = app->selectedScale;
    s.maximized = app->windowedMaximized;
    s.tickerEnabled = (unsigned)(app->tickerEnabled != 0);
    s.presentationEnhanced = (unsigned)(app->presentationEnhanced != 0);
    s.waterAnimation = (unsigned)(app->waterAnimation != 0);
    s.joystickSwap = (unsigned)(app->joystickSwap != 0);
    s.gameplayEnhanced = app->game.gameplayEnhanced;
    length = CeimGS_SettingsWrite(&s, text, sizeof(text));
    if (length <= 0 || !save_game_file(CEIMGS_SETTINGS_PATH, (const uint8_t *)text, (size_t)length, directory))
        MessageBoxW(NULL, L"Could not save CeimGS.ini in the game folder. Previous settings were retained.",
            CEIMGS_APP_TITLE L" - settings", MB_OK | MB_ICONWARNING);
}

static uint32_t key_mask(WPARAM key)
{
    switch (key)
    {
    case VK_LEFT:case 'A':return RASTAN_WIN_KEY_LEFT;
    case VK_RIGHT:case 'D':return RASTAN_WIN_KEY_RIGHT;
    case VK_UP:case 'W':return RASTAN_WIN_KEY_UP;
    case VK_DOWN:case 'S':return RASTAN_WIN_KEY_DOWN;
    case VK_SPACE:return RASTAN_WIN_KEY_ACTION;
    case 'Z':case VK_CONTROL:return RASTAN_WIN_KEY_ATTACK;
    default:return 0u;
    }
}
/* Borderless, monitor-sized Win32 presentation only. The original game clock,
 * controls, sound, 320x200 pixels and logical coordinates remain untouched.
 * Saving WINDOWPLACEMENT preserves maximized and restored windowed geometry. */
static int set_window_style(HWND hwnd, LONG_PTR style)
{
    SetLastError(ERROR_SUCCESS);
    return SetWindowLongPtrW(hwnd, GWL_STYLE, style) != 0 ||
           GetLastError() == ERROR_SUCCESS;
}

static int toggle_fullscreen(HWND hwnd, CeimGSApp *app)
{
    if (!app->fullscreen)
    {
        WINDOWPLACEMENT placement = {0};
        MONITORINFO monitor = {0};
        LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
        LONG_PTR borderless = (style & ~(LONG_PTR)WS_OVERLAPPEDWINDOW) |
                              (LONG_PTR)(WS_POPUP | WS_VISIBLE);
        placement.length = (UINT)sizeof(placement);
        monitor.cbSize = (DWORD)sizeof(monitor);
        if (!GetWindowPlacement(hwnd, &placement) ||
            !GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST),
                             &monitor) ||
            !set_window_style(hwnd, borderless))
            return 0;
        if (!SetWindowPos(hwnd, HWND_TOP,
                          monitor.rcMonitor.left, monitor.rcMonitor.top,
                          monitor.rcMonitor.right - monitor.rcMonitor.left,
                          monitor.rcMonitor.bottom - monitor.rcMonitor.top,
                          SWP_FRAMECHANGED | SWP_NOZORDER |
                          SWP_NOOWNERZORDER | SWP_SHOWWINDOW)) {
            (void)set_window_style(hwnd, style);
            (void)SetWindowPlacement(hwnd, &placement);
            (void)SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
                               SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE |
                               SWP_NOZORDER | SWP_NOOWNERZORDER);
            return 0;
        }
        app->windowedPlacement = placement;
        app->windowedStyle = style;
        app->fullscreen = 1;
    }
    else
    {
        RECT fullRect;
        LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
        if (!GetWindowRect(hwnd, &fullRect) ||
            !set_window_style(hwnd, app->windowedStyle))
            return 0;
        if (!SetWindowPlacement(hwnd, &app->windowedPlacement) ||
            !SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
                          SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE |
                          SWP_NOZORDER | SWP_NOOWNERZORDER)) {
            (void)set_window_style(hwnd, style);
            (void)SetWindowPos(hwnd, HWND_TOP,
                               fullRect.left, fullRect.top,
                               fullRect.right - fullRect.left,
                               fullRect.bottom - fullRect.top,
                               SWP_FRAMECHANGED | SWP_NOZORDER |
                               SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
            return 0;
        }
        app->fullscreen = 0;
    }
    /* WM_PAINT redraws the new geometry itself; do not request an erase. */
    InvalidateRect(hwnd, NULL, FALSE);
    return 1;
}

/* Native Windows chrome remains system-owned on Windows 10 and 11. */
static void apply_dark_caption(HWND hwnd, const CeimGSApp *app, const char *reason)
{
    const BOOL useDark = TRUE;
    HRESULT result = DwmSetWindowAttribute(hwnd, (DWORD)20,
                                        &useDark, (DWORD)sizeof(useDark));
    FILE *file = app->hostTraceEnabled ? open_log_append("CeimGS-caption.txt") : NULL;
    if (file != NULL)
    {
        fprintf(file, "%s dark_hr=0x%08lX native_ticker=1\n",
                reason, (unsigned long)result);
        fclose(file);
    }
}

static uint64_t ticker_elapsed_us(const CeimGSApp *app)
{
    LARGE_INTEGER now;
    if (app->captionFrequency.QuadPart > 0 && QueryPerformanceCounter(&now) &&
       now.QuadPart >= app->captionEpochCounter.QuadPart)
        return (uint64_t)((double)(now.QuadPart - app->captionEpochCounter.QuadPart)*
                          1000000.0 / (double)app->captionFrequency.QuadPart);
    return (GetTickCount64()-app->captionEpochMs) * 1000u;
}

/* The optional high-resolution waitable timer has no callback or worker.
 * Only the UI thread presents; game timer 1 and audio timer 2 stay unchanged. */
static void close_presentation_timer(CeimGSApp *app)
{
    if (app->presentationTimer != NULL)
    {
        (void)CancelWaitableTimer(app->presentationTimer);
        CloseHandle(app->presentationTimer);
        app->presentationTimer = NULL;
    }
}

static int arm_presentation_timer(CeimGSApp *app)
{
    LARGE_INTEGER delay;
    uint64_t now = ticker_elapsed_us(app);
    uint64_t remaining = app->presentationClock.nextUs > now ?
        app->presentationClock.nextUs - now:0u;
    /* Relative 100 ns units; never use zero (absolute FILETIME). */
    delay.QuadPart = remaining ? -(LONGLONG)(remaining * 10u) : -1;
    return SetWaitableTimer(app->presentationTimer, &delay, 0, NULL, NULL, FALSE) != 0;
}

static int configure_presentation(HWND hwnd, CeimGSApp *app, int enhanced)
{
    if (!enhanced)
    {
        if (SetTimer(hwnd, 3u, 16u, NULL) == 0u)
            return 0;
        close_presentation_timer(app);
        app->presentationEnhanced = 0;
        return 1;
    }
    if (app->presentationTimer != NULL)
    {
        KillTimer(hwnd, 3u);
        app->presentationEnhanced = 1;
        return 1;
    }
    if (app->captionFrequency.QuadPart <= 0)
        return 0;
    app->presentationTimer = CreateWaitableTimerExW(NULL, NULL,
        CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_MODIFY_STATE | SYNCHRONIZE);
    if (app->presentationTimer == NULL)
        return 0;
    CeimGS_PresentationClockArm(&app->presentationClock, ticker_elapsed_us(app));
    if (!arm_presentation_timer(app))
    {
        close_presentation_timer(app);
        return 0;
    }
    KillTimer(hwnd, 3u);
    app->presentationEnhanced = 1;
    return 1;
}

/* A failed enhancement must not silently change the game or its timing. */
static int fallback_presentation(HWND hwnd, CeimGSApp *app)
{
    const unsigned wasPaused = app->game.paused;
    close_presentation_timer(app);
    if (!configure_presentation(hwnd, app, 0))
        return 0;
    app->game.paused = 1u;
    if (!wasPaused && app->audio != NULL)
        (void)waveOutPause(app->audio);
    MessageBoxW(hwnd, L"High-resolution presentation is unavailable. Original presentation has been restored.",
        CEIMGS_APP_TITLE L" - presentation", MB_OK | MB_ICONWARNING);
    app->game.paused = wasPaused;
    app->frontendLastMs = GetTickCount64();
    app->lastGameplayMs = app->frontendLastMs;
    app->silentAudioMs = app->frontendLastMs;
    CeimGS_GameClockReset(&app->gameClock);
    if (!wasPaused && app->audio != NULL)
        (void)waveOutRestart(app->audio);
    return 1;
}

static int ensure_presentation(HWND hwnd, CeimGSApp *app)
{
    if (configure_presentation(hwnd, app, app->presentationEnhanced))
        return 1;
    return app->presentationEnhanced && fallback_presentation(hwnd, app);
}

/* All presentation modes use the same selected tier. During an actual
 * mouse-edge drag, preview the snapped client size until the drag commits. */
static CeimGSFullscreenViewport app_viewport(const CeimGSApp *app, int width, int height)
{
    if (!app->fullscreen && app->windowSizing == 2)
        return CeimGS_WindowedViewport(width, height);
    return CeimGS_ScaledViewport(width, height, app->selectedScale);
}

/* Use measured caption glyph boundaries and the narrowest reliable spacer.
 * Equal-width fallback preserves the nominal crawl duration. */
static void measure_native_ticker(HWND hwnd, CeimGSApp *app)
{
    RECT client = {0};
    CeimGSFullscreenViewport vp;
    NONCLIENTMETRICSW metrics = {0};
    HFONT font;
    HDC dc;
    HGDIOBJ previous;
    unsigned i;
    (void)GetClientRect(hwnd, &client);
    vp = app_viewport(app, (int)(client.right - client.left),
                                   (int)(client.bottom - client.top));
    app->captionInput = app->game.frontend.inputDeviceOffset == RAST_FRONTEND_INPUT_JOYSTICK;
    app->captionConnected = app->joystickConnected;
    app->captionWidth = vp.width;
    app->captionHeight = vp.height;
    app->captionScale = CeimGS_WindowedFitScale(vp.width, vp.height);
    if (!CeimGS_TickerBuildCrawl(app->captionCrawl,
        CEIMGS_TICKER_CHARS + 1u, app->captionInput, app->captionConnected,
        app->captionScale, vp.width, vp.height))return;
    app->captionNativeSpacerPixels = 0u;
    app->captionNativeSpacer = L'\0';
    for (i = 0u; i <= CEIMGS_TICKER_CHARS; ++i)
        app->captionNativeEdges[i] = i;
    metrics.cbSize = (UINT)sizeof(metrics);
    if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, metrics.cbSize, &metrics, 0))
        return;
    font = CreateFontIndirectW(&metrics.lfCaptionFont);
    if (font == NULL)
        return;
    dc = GetDC(hwnd);
    if (dc == NULL)
    {
        (void)DeleteObject(font);
        return;
    }
    previous = SelectObject(dc, font);
    if (previous != NULL && previous != HGDI_ERROR)
    {
        for (i = 1u; i <= CEIMGS_TICKER_CHARS; ++i)
        {
            SIZE extent;
            if (!GetTextExtentPoint32W(dc, app->captionCrawl, (int)i, &extent) ||
               extent.cx <= 0 || (unsigned)extent.cx <= app->captionNativeEdges[i - 1u])break;
            app->captionNativeEdges[i] = (unsigned)extent.cx;
        }
        if (i <= CEIMGS_TICKER_CHARS)
        {
            for (i = 0u; i <= CEIMGS_TICKER_CHARS; ++i)
                app->captionNativeEdges[i] = i;
        }
        else
        {
            /* Use only a present glyph with a repeatable positive advance.
             * Hair and thin spaces accommodate different caption fonts/DPI. */
            const wchar_t candidates[] = {L'\u200A', L'\u2009'};
            for (unsigned s = 0u; s < sizeof(candidates) / sizeof(candidates[0]); ++s)
            {
                const wchar_t hair = candidates[s];
                const wchar_t fourSpaces[] = {hair, hair, hair, hair};
                WORD glyph = 0xFFFFu;
                SIZE one, four;
                if (GetGlyphIndicesW(dc, &hair, 1, &glyph, GGI_MARK_NONEXISTING_GLYPHS) != GDI_ERROR &&
                   glyph != 0xFFFFu &&
                   GetTextExtentPoint32W(dc, &hair, 1, &one) &&
                   GetTextExtentPoint32W(dc, fourSpaces, 4, &four) &&
                   one.cx > 0 && four.cx == 4*one.cx &&
                   (uint64_t)(unsigned)one.cx*CEIMGS_TICKER_CHARS < app->captionNativeEdges[CEIMGS_TICKER_CHARS] &&
                   (app->captionNativeSpacerPixels == 0u || (unsigned)one.cx < app->captionNativeSpacerPixels)) {
                    app->captionNativeSpacerPixels = (unsigned)one.cx;
                    app->captionNativeSpacer = hair;
                }
            }
        }
        (void)SelectObject(dc, previous);
    }
    (void)ReleaseDC(hwnd, dc);
    (void)DeleteObject(font);
}

static void set_native_ticker_title(HWND hwnd, CeimGSApp *app, const wchar_t *title)
{
    if (wcscmp(app->captionLastText, title) != 0 && SetWindowTextW(hwnd, title))
        memcpy(app->captionLastText, title, (wcslen(title)+1u)*sizeof(wchar_t));
}

/* The native title is supplied enough complete repeated cycles for the
 * current window width; DWM still determines the final clipping. */
static void resize_native_ticker(HWND hwnd, CeimGSApp *app)
{
    RECT rect;
    unsigned width = 0u;
    size_t capacity;
    if (GetWindowRect(hwnd, &rect) && rect.right > rect.left)
        width = (unsigned)(rect.right - rect.left);
    capacity = CeimGS_TickerCapacity(width, app->captionNativeEdges[CEIMGS_TICKER_CHARS]);
    if (capacity != app->captionNativeCapacity)
    {
        FILE *file = app->hostTraceEnabled ? open_log_append("CeimGS-caption.txt") : NULL;
        app->captionNativeCapacity = capacity;
        if (file != NULL)
        {
            fprintf(file, "native_layout width_px=%u cycle_px=%u capacity=%zu spacer_px=%u\n",
                    width, app->captionNativeEdges[CEIMGS_TICKER_CHARS], capacity,
                    app->captionNativeSpacerPixels);
            fclose(file);
        }
    }
}

/* The game retains its existing 320x200 minimum client area. */
static void set_minimum_track_size(HWND hwnd, MINMAXINFO *limits)
{
    DWORD style = (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE);
    RECT minimum = {0, 0, CEIMGS_MIN_GAME_WIDTH, CEIMGS_MIN_GAME_HEIGHT};
    if ((style & WS_CAPTION) != WS_CAPTION)
        return;
    if (AdjustWindowRectEx(&minimum, style, FALSE, (DWORD)GetWindowLongPtrW(hwnd, GWL_EXSTYLE)))
    {
        LONG width = minimum.right - minimum.left, height = minimum.bottom - minimum.top;
        if (limits->ptMinTrackSize.x < width)
            limits->ptMinTrackSize.x = width;
        if (limits->ptMinTrackSize.y < height)
            limits->ptMinTrackSize.y = height;
    }
}

/* Measure actual native chrome in the same coordinate system as the
 * proposed sizing rectangle. No DPI-awareness policy change. */
static int window_chrome(HWND hwnd, int *extraWidth, int *extraHeight)
{
    RECT client, window;
    if (!GetClientRect(hwnd, &client) || !GetWindowRect(hwnd, &window))
        return 0;
    *extraWidth = (int)((window.right - window.left)-(client.right - client.left));
    *extraHeight = (int)((window.bottom - window.top)-(client.bottom - client.top));
    if (*extraWidth < 0 || *extraHeight < 0)
        return 0;
    return 1;
}

static int maximum_windowed_scale(const RECT *rect, int extraWidth, int extraHeight)
{
    MONITORINFO monitor = {0};
    monitor.cbSize = (DWORD)sizeof(monitor);
    if (!GetMonitorInfoW(MonitorFromRect(rect, MONITOR_DEFAULTTONEAREST), &monitor))
        return 1;
    return CeimGS_WindowedFitScale(
        (int)(monitor.rcWork.right - monitor.rcWork.left)-extraWidth,
        (int)(monitor.rcWork.bottom - monitor.rcWork.top)-extraHeight);
}

/* Snap the proposed outer rectangle; preserve the opposite drag edge.
 * Edge-only drags preserve the top or left origin on the other axis. */
static int snap_sizing_rect(HWND hwnd, CeimGSApp *app, WPARAM edge, RECT *rect)
{
    int extraWidth, extraHeight, scale, width, height;
    CeimGSSizingAxis axis = CEIMGS_SIZE_BOTH;
    if (app->fullscreen || !rect ||
       ((DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CAPTION) != WS_CAPTION ||
       !window_chrome(hwnd, &extraWidth, &extraHeight))return 0;
    if (edge == WMSZ_LEFT || edge == WMSZ_RIGHT)
        axis = CEIMGS_SIZE_WIDTH;
    else if (edge == WMSZ_TOP || edge == WMSZ_BOTTOM)
        axis = CEIMGS_SIZE_HEIGHT;
    else if (edge != WMSZ_TOPLEFT && edge != WMSZ_TOPRIGHT &&
            edge != WMSZ_BOTTOMLEFT && edge != WMSZ_BOTTOMRIGHT)return 0;
    scale = CeimGS_WindowedSnapScale(
        (int)(rect->right - rect->left)-extraWidth,
        (int)(rect->bottom - rect->top)-extraHeight,
        maximum_windowed_scale(rect, extraWidth, extraHeight), axis);
    width = 320*scale + extraWidth;
    height = 200*scale + extraHeight;
    if (edge == WMSZ_LEFT || edge == WMSZ_TOPLEFT || edge == WMSZ_BOTTOMLEFT)
        rect->left = rect->right - width;
    else
        rect->right = rect->left + width;
    if (edge == WMSZ_TOP || edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT)
        rect->top = rect->bottom - height;
    else
        rect->bottom = rect->top + height;
    return 1;
}

/* Restored windows follow the selected tier, clamped to this monitor's
 * work area. Never overwrite the shared preference during mode changes. */
static int ensure_windowed_client(HWND hwnd, CeimGSApp *app)
{
    RECT client, window;
    MONITORINFO monitor = {0};
    int extraWidth, extraHeight, scale, width, height, maximum, ok;
    LONG x, y;
    if (app->fullscreen || app->adjustingWindowSize || app->windowSizing ||
       IsIconic(hwnd) || IsZoomed(hwnd) ||
       ((DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CAPTION) != WS_CAPTION)return 1;
    if (!GetClientRect(hwnd, &client) || !GetWindowRect(hwnd, &window) ||
       !window_chrome(hwnd, &extraWidth, &extraHeight))return 0;
    monitor.cbSize = (DWORD)sizeof(monitor);
    if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor))
        return 0;
    maximum = CeimGS_WindowedFitScale(
        (int)(monitor.rcWork.right - monitor.rcWork.left)-extraWidth,
        (int)(monitor.rcWork.bottom - monitor.rcWork.top)-extraHeight);
    if (maximum < 1)
        maximum = 1;
    scale = app->selectedScale > (unsigned)maximum ? maximum : (int)app->selectedScale;
    if (scale < 1)
        scale = 1;
    width = 320*scale + extraWidth;
    height = 200*scale + extraHeight;
    if (client.right - client.left == 320*scale && client.bottom - client.top == 200*scale)
        return 1;
    x = window.left;
    y = window.top;
    if (x > monitor.rcWork.right - width)
        x = monitor.rcWork.right - width;
    if (y > monitor.rcWork.bottom - height)
        y = monitor.rcWork.bottom - height;
    if (x < monitor.rcWork.left)
        x = monitor.rcWork.left;
    if (y < monitor.rcWork.top)
        y = monitor.rcWork.top;
    app->adjustingWindowSize = 1;
    ok = SetWindowPos(hwnd, NULL, x, y, width, height,
        SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER) != 0;
    app->adjustingWindowSize = 0;
    return ok;
}

/* F9/F10 change only the shared presentation tier. A maximized or fullscreen
 * window stays in its current mode; restored windows resize around the game. */
static int step_display_scale(HWND hwnd, CeimGSApp *app, int increase)
{
    RECT client, window;
    int maximum, current, target, extraWidth, extraHeight;
    unsigned previous = app->selectedScale;
    if (IsIconic(hwnd) || !GetClientRect(hwnd, &client))
        return 0;
    if (app->fullscreen || IsZoomed(hwnd))
    {
        maximum = CeimGS_WindowedFitScale((int)(client.right - client.left), (int)(client.bottom - client.top));
    }
    else
    {
        if (!GetWindowRect(hwnd, &window) || !window_chrome(hwnd, &extraWidth, &extraHeight))
            return 0;
        maximum = maximum_windowed_scale(&window, extraWidth, extraHeight);
    }
    if (maximum < 1)
        maximum = 1;
    current = previous > (unsigned)maximum ? maximum : (int)previous;
    if (current < 1)
        current = 1;
    target = CeimGS_WindowedStepScale(current, maximum, increase);
    if(target==current)return 1; /* A limit press must not discard a larger saved tier. */
    app->selectedScale = (unsigned)target;
    if (!ensure_windowed_client(hwnd, app))
    {
        app->selectedScale = previous;
        return 0;
    }
    return 1;
}

/* Commit a deliberate mouse-edge resize, unlike a maximize/restore or move. */
static void commit_drag_scale(HWND hwnd, CeimGSApp *app)
{
    RECT client, window;
    int extraWidth, extraHeight;
    if (app->windowSizing != 2 || app->fullscreen || IsIconic(hwnd) || IsZoomed(hwnd))
        return;
    if (!GetClientRect(hwnd, &client) || !GetWindowRect(hwnd, &window) ||
       !window_chrome(hwnd, &extraWidth, &extraHeight))return;
    app->selectedScale = (unsigned)CeimGS_WindowedSnapScale(
        (int)(client.right - client.left), (int)(client.bottom - client.top),
        maximum_windowed_scale(&window, extraWidth, extraHeight), CEIMGS_SIZE_BOTH);
}

static void update_window_caption(HWND hwnd, CeimGSApp *app)
{
    ULONGLONG now, elapsed;
    wchar_t caption[CEIMGS_NATIVE_CAPACITY];
    CeimGSNativeTickerFrame frame;
    wchar_t status[128];
    (void)swprintf(status, 128u, L"CAMERA: %ls  |  SOUND: %ls  |  PRESENTATION: %ls  |  ",
        app->smoothCamera ? L"SMOOTH" : L"ORIGINAL",
        app->audioEnhanced ? L"ENHANCED" : L"ORIGINAL",
        app->presentationEnhanced ? L"ENHANCED" : L"ORIGINAL");
    if (!app->captionActive || app->fullscreen || IsIconic(hwnd))
        return;
    {
        RECT client = {0};
        CeimGSFullscreenViewport vp;
        (void)GetClientRect(hwnd, &client);
        vp = app_viewport(app, (int)(client.right - client.left),
                                   (int)(client.bottom - client.top));
        if (app->captionInput != (app->game.frontend.inputDeviceOffset == RAST_FRONTEND_INPUT_JOYSTICK) ||
           app->captionConnected != app->joystickConnected ||
           app->captionWidth != vp.width || app->captionHeight != vp.height) {
            measure_native_ticker(hwnd, app);
            resize_native_ticker(hwnd, app);
        }
    }
    now = GetTickCount64();
    elapsed = now - app->captionSampleStartMs;
    if (elapsed >= 1000u)
    {
        app->captionPresentationFps = (unsigned)
            ((ULONGLONG)app->captionPresentCount * 1000u / elapsed);
        app->captionGameplayUps = (unsigned)
            ((ULONGLONG)app->captionGameplayCount * 1000u / elapsed);
        app->captionPresentCount = 0u;
        app->captionGameplayCount = 0u;
        app->captionSampleStartMs = now;
    }
    frame = CeimGS_TickerNativeFrame(
        ticker_elapsed_us(app), app->captionNativeEdges, app->captionNativeSpacerPixels);
    if (CeimGS_TickerNativePaddedText(caption, app->captionNativeCapacity,
        app->captionPresentationFps, app->captionGameplayUps, frame.position, frame.padding,
        app->captionNativeSpacer, status, app->captionCrawl))
        set_native_ticker_title(hwnd, app, caption);
}

/* No caption timer or diagnostic counting while the title is hidden.
 * Check actual window style as WM_SIZE can arrive during a mode transition.
 * Rebase the sample on return; the elapsed-time crawl clock is independent. */
static void sync_caption_timer(HWND hwnd, CeimGSApp *app)
{
    int visible;
    if (!app->captionReady)
        return;
    visible = app->tickerEnabled && !app->fullscreen && !IsIconic(hwnd) &&
        (((DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION);
    if (!visible)
    {
        if (app->captionActive)
        {
            app->captionActive = 0;
            KillTimer(hwnd, 4u);
        }
        if (!app->tickerEnabled)
            set_native_ticker_title(hwnd, app, CEIMGS_APP_TITLE);
        return;
    }
    resize_native_ticker(hwnd, app);
    if (!app->captionActive)
    {
        if (SetTimer(hwnd, 4u, CEIMGS_TICKER_TIMER_MS, NULL) == 0u)
        {
            DWORD error = GetLastError();
            FILE *file = open_log_append("CeimGS-caption.txt");
            if (file != NULL)
            {
                fprintf(file, "native_caption_timer_failed error=%lu\n", (unsigned long)error);
                fclose(file);
            }
            set_native_ticker_title(hwnd, app, CEIMGS_APP_TITLE);
            return;
        }
        app->captionSampleStartMs = GetTickCount64();
        app->captionPresentCount = 0u;
        app->captionGameplayCount = 0u;
        app->captionLastText[0] = L'\0';
        app->captionActive = 1;
    }
    update_window_caption(hwnd, app);
}

static int refresh_frame(HWND hwnd, CeimGSApp *app)
{
    const uint8_t *page = app->game.visibleE1;
    CeimGSHostPanel hostPanel = CEIMGS_PANEL_NONE, noticePanel = CEIMGS_PANEL_NONE;
    if (app->batTimingEnabled && !bat_timing_active(app))
        CeimGS_BatTimingInterrupt(&app->batTiming);
    if (app->game.paused)
        CeimGS_GameClockReset(&app->gameClock);
    const int water = app->waterAnimation && app->game.play != NULL &&
        CeimGS_WaterPhase(app->game.play->session->newGame.phaseIndex);
    if (!app->game.paused && (app->smoothCamera || water) && app->running &&
       app->game.play != NULL && app->game.readyMsRemaining == 0u && !app->game.sessionEnded) {
        unsigned fraction = app->smoothCamera ? CeimGS_GameClockFraction(&app->gameClock, ticker_elapsed_us(app)) : 1000u;
        if (!CeimGS_PlayPresentWater(app->game.play, fraction, water, app->presentationE1))
            return 0;
        page = app->presentationE1;
    }
    if (app->game.paused || app->pause.quit || app->pause.settings)
    {
        memcpy(app->presentationE1, page, 65536u);
        if (app->pause.settings == CEIMGS_SETTINGS_HELP)
        {
            hostPanel = CEIMGS_PANEL_HELP;
            if (!CeimGS_GameHelpOverlay(&app->game, app->presentationE1))
                return 0;
        }
        else if (app->pause.settings == CEIMGS_SETTINGS_KEYBOARD)
        {
            hostPanel = CEIMGS_PANEL_KEYBOARD;
            if (!CeimGS_GameKeyboardOverlay(&app->game, app->presentationE1))
                return 0;
        }
        else if (app->pause.settings == CEIMGS_SETTINGS_JOYSTICK)
        {
            hostPanel = CEIMGS_PANEL_JOYSTICK;
            if (!CeimGS_GameJoystickOverlay(&app->game, app->presentationE1, app->joystickSwap))
                return 0;
        }
        else if (app->pause.settings == CEIMGS_SETTINGS_CHEATS)
        {
            hostPanel = CEIMGS_PANEL_CHEATS;
            if (!CeimGS_GameCheatsOverlay(&app->game, app->presentationE1))
                return 0;
        }
        else if (app->pause.settings == CEIMGS_SETTINGS_GAMEPLAY)
        {
            hostPanel = CEIMGS_PANEL_GAMEPLAY;
            if (!CeimGS_GameGameplayOverlay(&app->game, app->presentationE1))
                return 0;
        }
        else if (app->pause.settings == CEIMGS_SETTINGS_PRESENTATION)
        {
            hostPanel = CEIMGS_PANEL_PRESENTATION;
            if (!CeimGS_GamePresentationOverlay(&app->game, app->presentationE1, app->presentationEnhanced, app->waterAnimation))
                return 0;
        }
        else if (app->pause.settings == CEIMGS_SETTINGS_SOUND)
        {
            hostPanel = CEIMGS_PANEL_SOUND;
            if (!CeimGS_GameSoundOverlay(&app->game, app->presentationE1, app->audioEnhanced,
                app->soundRow, app->musicLevel, app->sfxLevel))return 0;
        }
        else if (app->pause.quit)
        {
            int ok = app->quitToWindows
                ? CeimGS_GameQuitOverlay(&app->game, app->presentationE1)
                : CeimGS_GameQuitChoicesOverlay(&app->game, app->presentationE1);
            hostPanel = app->quitToWindows ? CEIMGS_PANEL_QUIT : CEIMGS_PANEL_QUIT_CHOICES;
            if (!ok)
                return 0;
        }
        else
        {
            hostPanel = CEIMGS_PANEL_PAUSE;
            if (!Rastan_PauseOverlay(app->presentationE1, 65536u,
                app->game.resources->artE0 + 0x7D00u, 2430u))return 0;
        }
        page = app->presentationE1;
    }
    /* A preference notice is a second, nonmodal layer above the frozen
     * scene and PAUSED artwork. The actual modal panel retains priority. */
    if (!CeimGS_HostPauseHasMenu(&app->pause) &&
       app->noticePanel != CEIMGS_PANEL_NONE && app->noticeUntil > GetTickCount64()) {
        if (page != app->presentationE1)
            memcpy(app->presentationE1, page, 65536u);
        noticePanel = app->noticePanel;
        switch (noticePanel)
        {
        case CEIMGS_PANEL_CAMERA:
            if (!CeimGS_GameCameraOverlay(&app->game, app->presentationE1, app->smoothCamera))
                return 0;
            break;
        case CEIMGS_PANEL_AUTOFIRE:
            if (!CeimGS_GameAutoFireOverlay(&app->game, app->presentationE1, app->autoFire))
                return 0;
            break;
        case CEIMGS_PANEL_TICKER:
            if (!CeimGS_GameTickerOverlay(&app->game, app->presentationE1, app->tickerEnabled))
                return 0;
            break;
        case CEIMGS_PANEL_SCALE: {
            RECT client;
            int scale;
            if (!GetClientRect(hwnd, &client))
                return 0;
            scale = CeimGS_EffectiveScale(app->selectedScale, (int)(client.right - client.left), (int)(client.bottom - client.top));
            if (scale < 1)
                scale = 1;
            if (!CeimGS_GameScaleOverlay(&app->game, app->presentationE1, (unsigned)scale))
                return 0;
            break;
        }
        default: return 0;
        }
        page = app->presentationE1;
    }
    if (Rastan_WinDecodeShr320Bgra(page, 65536u,
        app->bgra, sizeof(app->bgra), 320u * 4u) != RASTAN_WIN_SHR_DECODE_OK)return 0;
    if (hostPanel != CEIMGS_PANEL_NONE)
        CeimGS_GameHostPanelBgra(&app->game, page, app->bgra, hostPanel);
    if (noticePanel != CEIMGS_PANEL_NONE)
        CeimGS_GameHostPanelBgra(&app->game, page, app->bgra, noticePanel);
    /* Presentation timer redraws only; original scene palette stays intact.
     * Windows-only panels have a fixed palette in their own rectangle. */
    InvalidateRect(hwnd, NULL, FALSE);
    UpdateWindow(hwnd);
    return 1;
}

static void runtime_failure(HWND hwnd, CeimGSApp *app)
{
    wchar_t message[1024];
    DWORD written;
    HANDLE log;
    const CeimGSPlay *p = app->game.play;
    app->running = 0;
    KillTimer(hwnd, 1u);
    KillTimer(hwnd, 2u);
    KillTimer(hwnd, 3u);
    close_presentation_timer(app);
    KillTimer(hwnd, 5u);
    app->noticeUntil = 0u;
    app->noticePanel = CEIMGS_PANEL_NONE;
    stop_music(app);
    (void)swprintf(message, sizeof(message) / sizeof(message[0]),
        L"Original execution stopped.\r\nFrame %u; player %04X,%04X; action %04X/%04X\r\n"
        L"Error %u; address %06X; pipeline %u; DCB %04X type %04X; memory errors %u.\r\n"
        L"Last complete frame is retained. Details: CeimGS-runtime-error.txt\r\n"
        L"Press 1 to restart or Escape to exit.",
        p != NULL ? (unsigned)p->engine.frameCounter : 0u,
        p != NULL ? (unsigned)p->player.posX : 0u, p != NULL ? (unsigned)p->player.posY : 0u,
        p != NULL ? (unsigned)p->player.action1 : 0u, p != NULL ? (unsigned)p->player.action2 : 0u,
        p != NULL ? p->error : 0u, p != NULL ? (unsigned)p->errorAddress : 0u,
        p != NULL ? (unsigned)p->report.pipelineResult : 0u, p != NULL ? (unsigned)p->errorDcb : 0u,
        p != NULL ? (unsigned)p->errorType : 0u,
        app->game.session != NULL ? app->game.session->memoryErrors : 0u);
    log = CreateFileW(L"CeimGS-runtime-error.txt", GENERIC_WRITE, FILE_SHARE_READ,
        NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (log != INVALID_HANDLE_VALUE)
    {
        const wchar_t bom = 0xFEFFu;
        (void)WriteFile(log, &bom, sizeof(bom), &written, NULL);
        (void)WriteFile(log, message, (DWORD)(wcslen(message)*sizeof(wchar_t)), &written, NULL);
        CloseHandle(log);
    }
    MessageBoxW(hwnd, message, CEIMGS_APP_TITLE L" - original execution boundary", MB_OK | MB_ICONERROR);
}

static void report_highscore_write_failure(HWND hwnd, CeimGSApp *app)
{
    if (!app->game.highScoreWriteFailed)
        return;
    app->game.highScoreWriteFailed = 0u;
    /* A modal warning pumps Windows messages. Freeze a resumed partner's
     * READY/gameplay/audio until it closes rather than consuming their turn. */
    unsigned wasPaused = app->game.paused;
    app->game.paused = 1u;
    if (app->audio != NULL)
        (void)waveOutPause(app->audio);
    MessageBoxW(hwnd, L"Could not write RASTAN/HIGHSCORES in the original "
        L"resource directory. The scores are retained in memory for this "
        L"session, but will not survive a restart. Check folder write permissions.",
        CEIMGS_APP_TITLE L" - high scores", MB_OK | MB_ICONWARNING);
    app->game.paused = wasPaused;
    app->lastGameplayMs = GetTickCount64();
    CeimGS_GameClockReset(&app->gameClock);
    if (!wasPaused && app->audio != NULL)
        (void)waveOutRestart(app->audio);
}

/* GAME OVER/name entry temporarily uses the frontend clock; the surviving
 * alternating player resumes the SAME session, not a new-game reset. */
static int resume_player(HWND hwnd, CeimGSApp *app)
{
    if (app->running || app->game.sessionEnded || app->game.play == NULL)
        return 1;
    app->keys = 0u;
    app->commands.length = 0u;
    app->commandSoundPending = 0u;
    app->resumeReleaseMask = 0u;
    const UINT keys[] = {VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN, 'A', 'D', 'W', 'S', VK_SPACE, 'Z', VK_CONTROL};
    for (unsigned i = 0u; i < sizeof(keys) / sizeof(keys[0]); ++i)
        if (GetAsyncKeyState((int)keys[i]) & 0x8000)
            app->resumeReleaseMask |= key_mask(keys[i]);
    app->resumeJoystickMask = joystick_keys(app);
    app->running = 1;
    app->lastGameplayMs = GetTickCount64();
    CeimGS_GameClockReset(&app->gameClock);
    if (SetTimer(hwnd, 1u, CEIMGS_GAME_WAKE_MS, NULL) == 0u ||
       !ensure_presentation(hwnd, app))return 0;
    start_music(hwnd, app);
    return 1;
}

static LRESULT CALLBACK rastan_wndproc(HWND hwnd, UINT message,
                                        WPARAM wparam, LPARAM lparam)
{
    CeimGSApp *app = (CeimGSApp *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (message)
    {
    case WM_NCCREATE:
    {
        const CREATESTRUCTW *creation = (const CREATESTRUCTW *)lparam;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)creation->lpCreateParams);
        return TRUE;
    }
    case WM_SYSKEYDOWN:
        /* Bare F10 is delivered as a system key on Windows. Do not steal Alt+F10. */
        if (wparam == VK_F10 && (lparam & 0x20000000L) == 0)
            return SendMessageW(hwnd, WM_KEYDOWN, wparam, lparam);
        /* Alt+Enter toggles fullscreen. Alt+Tab remains a Windows task switch;
         * never intercept Alt globally or send Enter to the game/frontend. */
        if (wparam == VK_RETURN && (lparam & 0x20000000L) != 0)
        {
            if (app != NULL && (lparam & 0x40000000L) == 0)
            {
                int ok;
                ok = toggle_fullscreen(hwnd, app);
                ensure_windowed_client(hwnd, app);
                if (!ok)
                    MessageBoxW(hwnd, L"Could not change fullscreen mode.",
                                CEIMGS_APP_TITLE, MB_OK | MB_ICONWARNING);
                else if (!app->fullscreen)
                {
                    app->windowedMaximized = (unsigned)(IsZoomed(hwnd) != 0);
                    apply_dark_caption(hwnd, app, "fullscreen-return");
                    measure_native_ticker(hwnd, app);
                }
                sync_caption_timer(hwnd, app);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        return DefWindowProcW(hwnd, message, wparam, lparam);
    case WM_SYSKEYUP:
        if (wparam == VK_F10 && (lparam & 0x20000000L) == 0)
            return 0;
        return DefWindowProcW(hwnd, message, wparam, lparam);
    case WM_SYSCHAR:
        /* TranslateMessage can generate a second Alt+Enter SYSCHAR. */
        if (wparam == VK_RETURN && (lparam & 0x20000000L) != 0)
            return 0;
        return DefWindowProcW(hwnd, message, wparam, lparam);
    case WM_KILLFOCUS:
        if (app != NULL)
        {
            app->keys = 0u;
            app->commands.length = 0u;
            app->joystickSuppressEdges = 1;
        }
        return 0;
    case WM_KEYUP:
        if (app != NULL)
        {
            app->keys &= ~key_mask(wparam);
            app->resumeReleaseMask &= ~key_mask(wparam);
        }
        return 0;
    case WM_KEYDOWN:
        if (app == NULL)
            return 0;
        if (app->pause.settings)
        {
            CeimGSSoundAction choice;
            const CeimGSSettingsPrompt requested = CeimGS_SettingsPromptForKey((unsigned)wparam);
            if (app->pause.settings == CEIMGS_SETTINGS_SOUND && CeimGS_SoundAdjust((unsigned)wparam, &app->soundRow, &app->musicLevel, &app->sfxLevel))
            {
                if (!refresh_frame(hwnd, app))
                    runtime_failure(hwnd, app);
                return 0;
            }
            if ((lparam & 0x40000000L) != 0)
                return 0;
            if (requested != CEIMGS_SETTINGS_NONE && requested != app->pause.settings)
            {
                app->game.paused = CeimGS_HostPauseSetSettings(&app->pause, requested);
                if (!refresh_frame(hwnd, app))
                    runtime_failure(hwnd, app);
                return 0;
            }
            if (app->pause.settings == CEIMGS_SETTINGS_SOUND)
            {
                choice = CeimGS_SoundSelect((unsigned)wparam);
                if (choice == CEIMGS_SOUND_NONE)
                    return 0;
                if (choice == CEIMGS_SOUND_ORIGINAL || choice == CEIMGS_SOUND_ENHANCED)
                {
                    flush_stereo_meter(app);
                    app->audioEnhanced = choice == CEIMGS_SOUND_ENHANCED;
                }
            }
            else if (app->pause.settings == CEIMGS_SETTINGS_GAMEPLAY)
            {
                const CeimGSGameplayAction selection = CeimGS_GameplaySelect((unsigned)wparam);
                if (selection == CEIMGS_GAMEPLAY_NONE)
                    return 0;
                if (selection == CEIMGS_GAMEPLAY_SELECT_ORIGINAL || selection == CEIMGS_GAMEPLAY_SELECT_ENHANCED)
                    CeimGS_GameSetGameplayEnhanced(&app->game,
                        (unsigned)(selection == CEIMGS_GAMEPLAY_SELECT_ENHANCED));
            }
            else if (app->pause.settings == CEIMGS_SETTINGS_JOYSTICK)
            {
                /* Match other modal preferences: a non-repeat key changes
                 * mapping, then the common resume path masks held buttons
                 * using the NEW mapping before gameplay resumes. */
                if (wparam == 'S')
                    app->joystickSwap = !app->joystickSwap;
                else if (wparam != VK_ESCAPE && wparam != VK_F3)
                    return 0;
            }
            else if (app->pause.settings == CEIMGS_SETTINGS_PRESENTATION)
            {
                CeimGSPresentationAction selection = CeimGS_PresentationSelect((unsigned)wparam);
                if (selection == CEIMGS_PRESENTATION_NONE)
                    return 0;
                if (selection == CEIMGS_PRESENTATION_WATER)
                    app->waterAnimation = !app->waterAnimation;
                if (selection == CEIMGS_PRESENTATION_ORIGINAL || selection == CEIMGS_PRESENTATION_ENHANCED)
                {
                    if (!configure_presentation(hwnd, app, selection == CEIMGS_PRESENTATION_ENHANCED))
                    {
                        MessageBoxW(hwnd, L"Could not select the requested presentation mode. Previous mode retained.",
                            CEIMGS_APP_TITLE L" - presentation", MB_OK | MB_ICONWARNING);
                        return 0;
                    }
                }
            }
            else if (requested != app->pause.settings && wparam != VK_ESCAPE)
                return 0;
            app->game.paused = CeimGS_HostPauseSetSettings(&app->pause, CEIMGS_SETTINGS_NONE);
            app->frontendLastMs = GetTickCount64();
            app->lastGameplayMs = app->frontendLastMs;
            CeimGS_GameClockReset(&app->gameClock);
            app->silentAudioMs = app->frontendLastMs;
            app->keys = 0u;
            app->commands.length = 0u;
            app->resumeReleaseMask = 0u;
            {
                const UINT keys[] = {VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN, 'A', 'D', 'W', 'S', VK_SPACE, 'Z', VK_CONTROL};
                for (unsigned i = 0u; i < sizeof(keys) / sizeof(keys[0]); ++i)
                    if (GetAsyncKeyState((int)keys[i]) & 0x8000)
                        app->resumeReleaseMask |= key_mask(keys[i]);
            }
            app->resumeJoystickMask = joystick_keys(app);
            app->joystickSuppressEdges = 1;
            if (!app->game.paused && app->audio != NULL)
                (void)waveOutRestart(app->audio);
            if (app->captionActive)
                update_window_caption(hwnd, app);
            if (!refresh_frame(hwnd, app))
                runtime_failure(hwnd, app);
            return 0;
        }
        if (CeimGS_SettingsPromptForKey((unsigned)wparam) != CEIMGS_SETTINGS_NONE && !app->pause.quit)
        {
            if ((lparam & 0x40000000L) != 0)
                return 0;
            const unsigned wasPaused = app->game.paused;
            app->noticePanel = CEIMGS_PANEL_NONE;
            app->noticeUntil = 0u;
            KillTimer(hwnd, 5u);
            app->game.paused = CeimGS_HostPauseSetSettings(&app->pause,
                CeimGS_SettingsPromptForKey((unsigned)wparam));
            app->keys = 0u;
            app->commands.length = 0u;
            if (app->game.play != NULL)
                app->game.play->scene.valid = 0u;
            if (!wasPaused && app->audio != NULL)
                (void)waveOutPause(app->audio);
            if (!refresh_frame(hwnd, app))
                runtime_failure(hwnd, app);
            return 0;
        }
        if (app->pause.quit)
        {
            CeimGSQuitAction choice;
            if ((lparam & 0x40000000L) != 0)
                return 0;
            choice = CeimGS_QuitSelect(!app->quitToWindows, (unsigned)wparam);
            if (choice == CEIMGS_QUIT_EXIT)
            {
                /* Player W exits directly; frontend Y confirms its exit. */
                DestroyWindow(hwnd);
            }
            else if (choice == CEIMGS_QUIT_TITLE)
            {
                /* T abandons the current playthrough without submitting
                 * a fabricated score, preserving the existing game owner. */
                stop_music(app); memset(&app->pause, 0, sizeof(app->pause));
                app->running = 0;
                app->keys = 0u;
                app->commandSoundPending = 0u;
                memset(&app->commands, 0, sizeof(app->commands));
                app->resumeReleaseMask = 0u;
                app->resumeJoystickMask = 0u;
                if (!CeimGS_GameQuitToTitle(&app->game))
                {
                    runtime_failure(hwnd, app);
                    return 0;
                }
                app->frontendLastMs = GetTickCount64();
                SetTimer(hwnd, 1u, CEIMGS_FRONTEND_TICK_MS, NULL);
                start_music(hwnd, app);
                if (!refresh_frame(hwnd, app))
                    runtime_failure(hwnd, app);
            }
            else if (choice == CEIMGS_QUIT_CONTINUE)
            {
                /* Closing the quit panel removes only its own freeze reason. */
                app->game.paused = CeimGS_HostPauseSetQuit(&app->pause, 0u);
                app->frontendLastMs = GetTickCount64();
                app->lastGameplayMs = app->frontendLastMs;
                app->silentAudioMs = app->frontendLastMs;
                CeimGS_GameClockReset(&app->gameClock);
                if (!app->game.paused)
                {
                    const UINT keys[] = {VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN, 'A', 'D', 'W', 'S', VK_SPACE, 'Z', VK_CONTROL};
                    app->resumeReleaseMask = 0u;
                    for (unsigned i = 0u; i < sizeof(keys) / sizeof(keys[0]); ++i)
                        if (GetAsyncKeyState((int)keys[i]) & 0x8000)
                            app->resumeReleaseMask |= key_mask(keys[i]);
                    app->resumeJoystickMask = joystick_keys(app);
                    if (app->audio != NULL)
                        (void)waveOutRestart(app->audio);
                }
                if (!refresh_frame(hwnd, app))
                    runtime_failure(hwnd, app);
            }
            return 0;
        }
        if (wparam == VK_ESCAPE)
        {
            if ((lparam & 0x40000000L) != 0)
                return 0;
            const unsigned wasPaused = app->game.paused;
            app->quitToWindows = (!app->running || app->game.play == NULL || app->game.demoActive);
            app->noticePanel = CEIMGS_PANEL_NONE;
            app->noticeUntil = 0u;
            KillTimer(hwnd, 5u);
            app->game.paused = CeimGS_HostPauseSetQuit(&app->pause, 1u);
            app->commands.length = 0u;
            app->keys = 0u;
            if (app->game.play != NULL)
                app->game.play->scene.valid = 0u;
            if (!wasPaused && app->audio != NULL)
                (void)waveOutPause(app->audio);
            if (!refresh_frame(hwnd, app))
                runtime_failure(hwnd, app);
            return 0;
        }
        {
            const CeimGSToggle toggle = CeimGS_ToggleForKey((unsigned)wparam);
            if (toggle != CEIMGS_TOGGLE_NONE)
            {
                if (!CeimGS_HostPauseAllowsToggle(&app->pause, (lparam & 0x40000000L) != 0))
                    return 0;
                switch (toggle)
                {
                case CEIMGS_TOGGLE_AUTOFIRE:
                    app->autoFire = !app->autoFire;
                    app->noticePanel = CEIMGS_PANEL_AUTOFIRE;
                    break;
                case CEIMGS_TOGGLE_CAMERA:
                    app->smoothCamera = !app->smoothCamera;
                    app->noticePanel = CEIMGS_PANEL_CAMERA;
                    break;
                case CEIMGS_TOGGLE_TICKER:
                    app->tickerEnabled = !app->tickerEnabled;
                    app->noticePanel = CEIMGS_PANEL_TICKER;
                    sync_caption_timer(hwnd, app);
                    break;
                case CEIMGS_TOGGLE_SCALE_DOWN:
                case CEIMGS_TOGGLE_SCALE_UP:
                    if (!step_display_scale(hwnd, app, toggle == CEIMGS_TOGGLE_SCALE_UP))
                    {
                        MessageBoxW(hwnd, L"Could not change display scale.", CEIMGS_APP_TITLE, MB_OK | MB_ICONWARNING);
                        return 0;
                    }
                    app->noticePanel = CEIMGS_PANEL_SCALE;
                    break;
                default: return 0;
                }
                /* Latest toggle owns the same 1.5-second notice in either
                 * window mode, without altering simulation or audio clocks. */
                app->noticeUntil = GetTickCount64()+1500u;
                (void)SetTimer(hwnd, 5u, 1500u, NULL);
                if (app->captionActive)
                    update_window_caption(hwnd, app);
                if (!refresh_frame(hwnd, app))
                    runtime_failure(hwnd, app);
                return 0;
            }
        }
        /* Device switching is a native-host preference even during pause.
         * Do not change the engine's active sampled-input ABI or demo target. */
        if (app->running && (wparam == 'J' || wparam == 'K') &&
           (lparam & 0x40000000L) == 0) {
            app->game.frontend.inputDeviceOffset = wparam == 'J' ?
                RAST_FRONTEND_INPUT_JOYSTICK:RAST_FRONTEND_INPUT_KEYBOARD;
            app->keys = 0u;
            app->commands.length = 0u;
            if (wparam == 'K')
                app->resumeJoystickMask = 0u;
            if (app->captionActive)
                update_window_caption(hwnd, app);
            return 0;
        }
        if (app->running && !app->game.paused && !app->game.demoActive)
        {
            unsigned command = CeimGS_CommandKey(&app->commands, (unsigned)wparam, (lparam & 0x40000000L) != 0);
            if (command != RASTAN_COMMAND_NONE)
            {
                if (command == RASTAN_COMMAND_INVULNERABILITY)
                {
                    app->game.play->invulnerable ^= 1u;
                    CeimGS_MusicCommandFeedback(&app->music);
                }
                if (command == RASTAN_COMMAND_SKIP && app->game.readyMsRemaining == 0u &&
                   CeimGS_PlaySkipSublevel(app->game.play)) {
                    /* A skip rebuilds audio. Submit after new MusicInit, before
                     * buffer priming; narrative skips defer to their new score. */
                    app->commandSoundPending = 1u;
                    if (!app->game.play->roundIntroPending)
                        start_music(hwnd, app);
                }
                /* D begins DEATHDEFIER but is also right movement (WASD).
                 * Keep that initial D key usable for ordinary gameplay. */
                if (!CeimGS_CommandFeedsGameplayMovement(
                       &app->commands, (unsigned)wparam, command))
                    return 0;
            }
        }
        if (wparam == 'P' && app->running && (lparam & 0x40000000L) == 0)
        {
            app->game.paused = CeimGS_HostPauseToggleManual(&app->pause);
            app->keys = 0u;
            CeimGS_GameClockReset(&app->gameClock);
            /* Pause is a presentation discontinuity: never interpolate back
             * to a pre-pause pose on the first resumed presentation. */
            if (app->game.play != NULL)
                app->game.play->scene.valid = 0u;
            if (app->game.paused)
            {
                if (app->audio != NULL)
                    (void)waveOutPause(app->audio);
            }
            else
            {
                app->resumeReleaseMask = 0u;
                const UINT keys[] = {VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN, 'A', 'D', 'W', 'S', VK_SPACE, 'Z', VK_CONTROL};
                for (unsigned i = 0u; i < sizeof(keys) / sizeof(keys[0]); ++i)
                    if (GetAsyncKeyState((int)keys[i]) & 0x8000)
                        app->resumeReleaseMask |= key_mask(keys[i]);
                app->resumeJoystickMask = joystick_keys(app);
                app->lastGameplayMs = GetTickCount64();
                app->silentAudioMs = app->lastGameplayMs;
                if (app->audio != NULL)
                    (void)waveOutRestart(app->audio);
            }
            if (!refresh_frame(hwnd, app))
                runtime_failure(hwnd, app);
            return 0;
        }
        if (app->game.paused)
            return 0;
        if (wparam == VK_RETURN && app->running && (lparam & 0x40000000L) == 0 &&
           CeimGS_GameCanSkipEnding(&app->game)) {
            stop_music(app);
            if (!CeimGS_GameSkipEnding(&app->game))
            {
                runtime_failure(hwnd, app);
                return 0;
            }
            app->running = 0;
            app->keys = 0u;
            app->commandSoundPending = 0u;
            memset(&app->commands, 0, sizeof(app->commands));
            app->resumeReleaseMask = 0u;
            app->resumeJoystickMask = 0u;
            app->frontendLastMs = GetTickCount64();
            SetTimer(hwnd, 1u, CEIMGS_FRONTEND_TICK_MS, NULL);
            start_music(hwnd, app);
            if (!refresh_frame(hwnd, app))
                runtime_failure(hwnd, app);
            return 0;
        }
        if (wparam == 'M' && (lparam & 0x40000000L) == 0 && app->running)
        {
            app->musicEnabled = !app->musicEnabled;
            if (app->audio != NULL || app->game.play->outro != NULL)
                update_music_mute(app);
            else
                start_music(hwnd, app);
            return 0;
        }
        if (app->running && app->game.demoActive && (wparam == '1' || wparam == '5'))
        {
            stop_music(app);
            app->running = 0;
            app->keys = 0u;
            app->game.demoActive = 0u;
            app->game.sessionEnded = 1u;
            app->game.frontend.dpC0 = 0xFFFFu;
            app->frontendLastMs = GetTickCount64();
            SetTimer(hwnd, 1u, CEIMGS_FRONTEND_TICK_MS, NULL);
            if (!CeimGS_AttractBegin(&app->game))
            {
                runtime_failure(hwnd, app);
                return 0;
            }
        }
        if (app->running)
        {
            app->keys |= key_mask(wparam)&~app->resumeReleaseMask;
            return 0;
        }
        if ((lparam & 0x40000000L) != 0)
            return 0;
        if (app->game.attract.scene == RASTAN_ATTRACT_GAME_OVER)
            return 0;
        if (app->game.attract.scene == RASTAN_ATTRACT_NAME_ENTRY)
        {
            if (wparam == VK_RETURN || wparam == VK_BACK || (wparam >= 32u && wparam <= 126u))
            {
                if (!CeimGS_AttractKey(&app->game, (uint8_t)(wparam | 0x80u)) || !refresh_frame(hwnd, app))
                    runtime_failure(hwnd, app);
                else if (!resume_player(hwnd, app))
                    runtime_failure(hwnd, app);
                else if (!app->running && app->game.attract.scene == RASTAN_ATTRACT_TITLE)
                    start_music(hwnd, app);
                report_highscore_write_failure(hwnd, app);
            }
            return 0;
        }
        if (wparam == '5')
        {
            if (!CeimGS_AttractCoin(&app->game) || !refresh_frame(hwnd, app))
                runtime_failure(hwnd, app);
            return 0;
        }
        if (wparam == '1' || wparam == '2' || wparam == 'J' || wparam == 'K')
        {
            CeimGSGameStatus status = CeimGS_GameMenuKey(&app->game,
                (uint8_t)((uint8_t)wparam | 0x80u));
            if (status == CEIMGS_GAME_SESSION_NOT_CONNECTED)
            {
                SYSTEMTIME now;
                RastanRngReadTimeHex clock;
                GetLocalTime(&now);
                clock.mmss = (uint16_t)((now.wMinute << 8u) | now.wSecond);
                clock.yyhh = (uint16_t)(((now.wYear - 1900u) << 8u) | now.wHour);
                clock.mmdd = (uint16_t)(((now.wMonth - 1u) << 8u) | (now.wDay - 1u));
                clock.dayOfWeek = now.wDayOfWeek;
                stop_music(app);
                if (app->batTimingEnabled)
                    memset(&app->batTiming, 0, sizeof(app->batTiming));
                memset(&app->pause, 0, sizeof(app->pause));
                status = CeimGS_GamePrepareSession(&app->game, &clock);
                if (status == CEIMGS_GAME_OK && !CeimGS_GameBeginReady(&app->game))
                    status = CEIMGS_GAME_SESSION_INIT_FAILED;
                if (status == CEIMGS_GAME_OK && refresh_frame(hwnd, app))
                {
                    app->keys = 0u;
                    app->commands.length = 0u;
                    app->resumeJoystickMask = joystick_keys(app);
                    /* The short host wake interval does not determine game speed. */
                    memset(&app->gameClock, 0, sizeof(app->gameClock));
                    if (SetTimer(hwnd, 1u, CEIMGS_GAME_WAKE_MS, NULL) != 0u && ensure_presentation(hwnd, app))
                    {
                        app->running = 1;
                        app->lastGameplayMs = GetTickCount64();
                        if (app->batTimingEnabled)
                        {
                            app->loggedStallWaves = 0u;
                            app->gameplayStartedMs = app->lastGameplayMs;
                        }
                        start_music(hwnd, app);
                        SetTimer(hwnd, 2u, 10u, NULL);
                    }
                    else
                        runtime_failure(hwnd, app);
                }
                else if (status == CEIMGS_GAME_INPUT_UNAVAILABLE)
                {
                    MessageBoxW(hwnd, L"Joystick input is not connected. Press K, then 1 for keyboard play.",
                        CEIMGS_APP_TITLE L" - select keyboard", MB_OK | MB_ICONINFORMATION);
                }
                else
                    runtime_failure(hwnd, app);
            }
            else if (status != CEIMGS_GAME_OK)
                runtime_failure(hwnd, app);
            else if (!refresh_frame(hwnd, app))
                runtime_failure(hwnd, app);
        }
        else if ((wparam >= 32u && wparam <= 126u) || wparam == VK_RETURN)
        {
            /* The original any-key attract exit joins the separate $03DC
             * selection page. Device/start keys above retain their handlers. */
            if (!CeimGS_AttractMenu(&app->game) || !refresh_frame(hwnd, app))
                runtime_failure(hwnd, app);
        }
        return 0;
    case WM_TIMER:
    {
        CeimGSJoystickSample joystick = {0};
        /* Modal audio/error handling can pump messages inside a game tick. */
        if (app != NULL && wparam == 1u && app->gameClockBusy)
            return 0;
        /* The keyboard information/settings menu owns input; no controller command or
         * attract/READY/gameplay tick can escape into the underlying scene. */
        if (app != NULL && app->pause.settings && wparam == 1u)
        {
            app->frontendLastMs = GetTickCount64();
            CeimGS_GameClockReset(&app->gameClock);
            return 0;
        }
        if (app != NULL && wparam == 1u)
        {
            if (GetForegroundWindow() == hwnd && !IsIconic(hwnd))
            {
                uint32_t pressed;
                unsigned command;
                joystick = joystick_sample(app->joystickSwap);
                pressed = CeimGS_PadPressed(
                    app->joystickConnected && app->joystickPreviousId == joystick.id ?
                        app->joystickPreviousButtons:0u, joystick.buttons);
                if (app->joystickSuppressEdges)
                    pressed = 0u;
                app->joystickSuppressEdges = 0;
                app->joystickConnected = joystick.connected;
                app->joystickPreviousId = joystick.id;
                app->joystickPreviousButtons = joystick.buttons;
                app->resumeJoystickMask &= joystick.keys;
                if (pressed != 0u)
                {
                    const int nameEntry = !app->running &&
                        app->game.attract.scene == RASTAN_ATTRACT_NAME_ENTRY;
                    const int gameOver = !app->running &&
                        app->game.attract.scene == RASTAN_ATTRACT_GAME_OVER;
                    if (app->game.frontend.inputDeviceOffset != RAST_FRONTEND_INPUT_JOYSTICK)
                    {
                        if (!app->running && !app->pause.quit && !nameEntry && !gameOver)
                        {
                            /* Use the original J selector/menu presentation. */
                            (void)SendMessageW(hwnd, WM_KEYDOWN, 'J', 0);
                        }
                        else
                        {
                            app->game.frontend.inputDeviceOffset = RAST_FRONTEND_INPUT_JOYSTICK;
                            app->keys = 0u;
                        }
                    }
                    /* A paused demo must resume through P; an active
                     * demo can be interrupted through the existing 1 path. */
                    command = CeimGS_PadCommand(pressed, app->running,
                        app->game.demoActive && !app->game.paused,
                        app->pause.quit, app->quitToWindows, nameEntry || gameOver);
                    if (command == 0u)
                        command = CeimGS_PadEndingCommand(pressed, app->joystickSwap,
                            app->running && !app->pause.quit &&
                            !(app->resumeJoystickMask & RASTAN_WIN_KEY_ATTACK) &&
                            CeimGS_GameCanSkipEnding(&app->game));
                    if (command != 0u)
                    {
                        /* Reuse the exact keyboard start/pause/quit owner.
                         * Do not advance gameplay on a command transition. */
                        (void)SendMessageW(hwnd, WM_KEYDOWN, (WPARAM)command, 0);
                        return 0;
                    }
                }
            }
            else
            {
                app->joystickSuppressEdges = 1;
            }
        }
        if (app != NULL && wparam == 5u)
        {
            if (GetTickCount64() >= app->noticeUntil)
            {
                KillTimer(hwnd, 5u);
                app->noticeUntil = 0u;
                app->noticePanel = CEIMGS_PANEL_NONE;
                if (!refresh_frame(hwnd, app))
                    runtime_failure(hwnd, app);
            }
            return 0;
        }
        if (app != NULL && wparam == 4u)
        {
            update_window_caption(hwnd, app);
            return 0;
        }
        /* Freeze title/story/score/attract progression behind the question.
         * Gameplay and demo are already frozen by game.paused above. */
        if (app != NULL && app->pause.quit && wparam == 1u)
        {
            CeimGS_GameClockReset(&app->gameClock);
            app->frontendLastMs = GetTickCount64();
            return 0;
        }
        if (app != NULL && wparam == 3u)
        {
            if (!app->presentationEnhanced && app->running && !refresh_frame(hwnd, app))
                runtime_failure(hwnd, app);
            return 0;
        }
        if (app != NULL && wparam == 2u)
        {
            pump_music(hwnd, app);
            return 0;
        }
        if (app != NULL && !app->running && wparam == 1u)
        {
            CeimGSAttractScene before = app->game.attract.scene;
            ULONGLONG now = GetTickCount64();
            unsigned elapsed = (unsigned)(now - app->frontendLastMs);
            app->frontendLastMs = now;
            if (app->game.attract.scene == RASTAN_ATTRACT_GAME_OVER && app->game.attract.awaitGameOverAudio)
            {
                unsigned slot;
                int settled = 1;
                if (app->audio == NULL)
                    CeimGS_AttractGameOverAudioDone(&app->game, 0);
                else
                {
                    for (slot = 0u; slot < RASTAN_SFX_SLOT_COUNT; ++slot)
                        if ((int16_t)app->music.sfx.slotWord0[slot] >= 0)
                            settled = 0;
                    if (settled)
                        CeimGS_AttractGameOverAudioDone(&app->game, app->music.sampledAccepted != 0u);
                }
            }
            if (!CeimGS_AttractTick(&app->game, elapsed))
            {
                runtime_failure(hwnd, app);
                return 0;
            }
            report_highscore_write_failure(hwnd, app);
            if (!app->game.sessionEnded && app->game.play != NULL)
            {
                if (!resume_player(hwnd, app))
                {
                    runtime_failure(hwnd, app);
                    return 0;
                }
            }
            else if (app->game.attract.scene == RASTAN_ATTRACT_DEMO)
            {
                SYSTEMTIME time;
                RastanRngReadTimeHex clock;
                GetLocalTime(&time);
                clock.mmss = (uint16_t)((time.wMinute << 8u) | time.wSecond);
                clock.yyhh = (uint16_t)(((time.wYear - 1900u) << 8u) | time.wHour);
                clock.mmdd = (uint16_t)(((time.wMonth - 1u) << 8u) | (time.wDay - 1u));
                clock.dayOfWeek = time.wDayOfWeek;
                stop_music(app);
                memset(&app->pause, 0, sizeof(app->pause));
                if (CeimGS_GameBeginDemo(&app->game, &clock) != CEIMGS_GAME_OK)
                {
                    runtime_failure(hwnd, app);
                    return 0;
                }
                app->running = 1;
                app->lastGameplayMs = GetTickCount64();
                app->keys = 0u;
                CeimGS_GameClockReset(&app->gameClock);
                memset(&app->commands, 0, sizeof(app->commands));
                app->commandSoundPending = 0u;
                app->resumeReleaseMask = 0u;
                app->resumeJoystickMask = 0u;
                /* Demo needs the same presentation clock as player gameplay.
                 * Quitting previously removed timer3 and left only audio/ticks. */
                if (SetTimer(hwnd, 1u, CEIMGS_GAME_WAKE_MS, NULL) == 0u ||
                   !ensure_presentation(hwnd, app)) { runtime_failure(hwnd, app); return 0; }
                start_music(hwnd, app);
            }
            else if (before != RASTAN_ATTRACT_TITLE && app->game.attract.scene == RASTAN_ATTRACT_TITLE)
                start_music(hwnd, app);
            if (!refresh_frame(hwnd, app))
                runtime_failure(hwnd, app);
            return 0;
        }
        if (app != NULL && app->running && wparam == 1u)
        {
            uint64_t nowUs;
            unsigned due, rebases;
            if (app->game.paused)
            {
                CeimGS_GameClockReset(&app->gameClock);
                if (app->batTimingEnabled)
                    CeimGS_BatTimingInterrupt(&app->batTiming);
                return 0;
            }
            if (app->game.readyMsRemaining != 0u)
            {
                ULONGLONG now = GetTickCount64();
                ULONGLONG elapsed = now - app->lastGameplayMs;
                app->lastGameplayMs = now;
                CeimGS_GameClockReset(&app->gameClock);
                CeimGS_GameAdvanceReady(&app->game,
                    elapsed > CEIMGS_READY_MS ? CEIMGS_READY_MS : (unsigned)elapsed);
                if (app->game.readyMsRemaining == 0u)
                {
                    if (!refresh_frame(hwnd, app))
                        runtime_failure(hwnd, app);
                    else
                    {
                        /* Start both the deadline grid and the independent
                         * wall-time observation at the visible READY exit. */
                        nowUs = ticker_elapsed_us(app);
                        CeimGS_GameClockArm(&app->gameClock, nowUs);
                        if (app->batTimingEnabled)
                            sample_bat_timing(app, nowUs);
                    }
                }
                return 0;
            }
            nowUs = ticker_elapsed_us(app);
            rebases = app->gameClock.rebases;
            due = CeimGS_GameClockDue(&app->gameClock, nowUs);
            if (app->batTimingEnabled && app->gameClock.rebases != rebases)
                CeimGS_BatTimingInterrupt(&app->batTiming);
            if (due == 0u)
                return 0;
            app->gameClockBusy = 1;
            for (unsigned tick = 0u; tick < due; ++tick)
            {
                /* Every original update gets exactly 50 simulation ms.
                 * Do not pass host jitter into game-side elapsed delays. */
                const unsigned elapsedMs = CEIMGS_GAME_TICK_MS;
                const unsigned phase = app->game.session->newGame.phaseIndex;
                const unsigned respawns = app->game.play->respawns;
                uint32_t input = (app->game.frontend.inputDeviceOffset == RAST_FRONTEND_INPUT_JOYSTICK &&
                    joystick.connected) ? (joystick.keys&~app->resumeJoystickMask) : app->keys;
                int traceThis = app->encounterTrace != NULL && app->encounterTraceCalls < 24000u &&
                    !app->game.demoActive && encounter_trace_phase(phase);
                CeimGSGameStatus status;
                if (traceThis)
                {
                    ++app->encounterTraceCalls;
                    trace_encounter_snapshot(app, "before", input, elapsedMs);
                }
                app->game.play->singleAttack = (uint8_t)(!app->autoFire);
                if (app->batTimingEnabled)
                    sample_bat_timing(app, ticker_elapsed_us(app));
                if (app->warriorTrace != NULL && !app->game.demoActive && phase == 0u)
                {
                    app->game.play->warriorTrace = trace_warrior_terrain;
                    app->game.play->warriorTraceUser = app;
                }
                status = CeimGS_GameFrameElapsed(&app->game, input, elapsedMs);
                if (app->game.play != NULL)
                {
                    app->game.play->warriorTrace = NULL;
                    app->game.play->warriorTraceUser = NULL;
                }
                nowUs = ticker_elapsed_us(app);
                if (app->batTimingEnabled)
                    sample_bat_timing(app, nowUs);
                if (traceThis)
                {
                    trace_encounter_snapshot(app, "after", input, elapsedMs);
                    if (app->encounterTraceCalls >= 24000u)
                        close_encounter_trace(app);
                }
                if (app->captionActive)
                    ++app->captionGameplayCount;
                if (app->hostTraceEnabled)
                    log_progress(app);
                if (status != CEIMGS_GAME_OK)
                {
                    runtime_failure(hwnd, app);
                    break;
                }
                if (app->game.sessionEnded)
                {
                    stop_music(app);
                    app->running = 0;
                    app->keys = 0u;
                    CeimGS_GameClockReset(&app->gameClock);
                    app->frontendLastMs = GetTickCount64();
                    SetTimer(hwnd, 1u, CEIMGS_FRONTEND_TICK_MS, NULL);
                    start_music(hwnd, app);
                    break;
                }
                app->lastGameplayMs = GetTickCount64();
                if (app->batTimingEnabled)
                    log_bat_wave(app);
                pump_music(hwnd, app);
                if (!app->running || app->game.paused || app->game.readyMsRemaining != 0u)
                {
                    CeimGS_GameClockReset(&app->gameClock);
                    break;
                }
                if (phase != app->game.session->newGame.phaseIndex || respawns != app->game.play->respawns)
                {
                    /* A new phase/life owns its own time origin. Never apply
                     * an old life's outstanding update to the new scene. */
                    CeimGS_GameClockArm(&app->gameClock, nowUs); break;
                }
            }
            app->gameClockBusy = 0;
        }
        return 0;
    }
    case WM_SETTINGCHANGE:
#ifdef WM_DPICHANGED
    case WM_DPICHANGED:
#endif
    {
        LRESULT result = DefWindowProcW(hwnd, message, wparam, lparam);
        if (app != NULL && app->captionReady)
        {
            ensure_windowed_client(hwnd, app);
            measure_native_ticker(hwnd, app);
            sync_caption_timer(hwnd, app);
        }
        return result;
    }
    case WM_GETMINMAXINFO:
        (void)DefWindowProcW(hwnd, message, wparam, lparam);
        set_minimum_track_size(hwnd, (MINMAXINFO *)lparam);
        return 0;
    case WM_ENTERSIZEMOVE:
        if (app != NULL)
            app->windowSizing = 1;
        return DefWindowProcW(hwnd, message, wparam, lparam);
    case WM_SIZING:
        if (app != NULL && snap_sizing_rect(hwnd, app, wparam, (RECT *)lparam))
        {
            app->windowSizing = 2;
            return TRUE;
        }
        return DefWindowProcW(hwnd, message, wparam, lparam);
    case WM_EXITSIZEMOVE:
        if (app != NULL)
        {
            commit_drag_scale(hwnd, app);
            app->windowSizing = 0;
            ensure_windowed_client(hwnd, app);
            sync_caption_timer(hwnd, app);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return DefWindowProcW(hwnd, message, wparam, lparam);
    case WM_SIZE:
        if (app != NULL)
        {
            if (!app->fullscreen && (((DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION))
            {
                if (wparam == SIZE_MAXIMIZED)
                    app->windowedMaximized = 1u;
                else if (wparam == SIZE_RESTORED)
                    app->windowedMaximized = 0u;
            }
            if (wparam == SIZE_RESTORED)
                ensure_windowed_client(hwnd, app);
            sync_caption_timer(hwnd, app);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return DefWindowProcW(hwnd, message, wparam, lparam);
    case WM_PAINT:
    {
        PAINTSTRUCT paint;
        RECT area;
        HDC dc = BeginPaint(hwnd, &paint);
        GetClientRect(hwnd, &area);
        if (app != NULL)
        {
            int x = 0, y = 0;
            int width = area.right - area.left;
            int height = area.bottom - area.top;
            {
                CeimGSFullscreenViewport vp = app_viewport(app, width, height);
                /* Do not clear the game viewport to black every paint:
                 * on fullscreen hardware that reveals a black flash before
                 * StretchDIBits. Paint only the letterbox margins. */
                HBRUSH black = (HBRUSH)GetStockObject(BLACK_BRUSH);
                RECT bar;
                if (vp.width <= 0 || vp.height <= 0)
                {
                    (void)FillRect(dc, &area, black);
                }
                else
                {
                    if (vp.width < width)
                    {
                        bar = area;
                        bar.right = vp.x;
                        (void)FillRect(dc, &bar, black);
                        bar.left = vp.x + vp.width;
                        bar.right = area.right;
                        (void)FillRect(dc, &bar, black);
                    }
                    if (vp.height < height)
                    {
                        bar = area;
                        bar.bottom = vp.y;
                        (void)FillRect(dc, &bar, black);
                        bar.top = vp.y + vp.height;
                        bar.bottom = area.bottom;
                        (void)FillRect(dc, &bar, black);
                    }
                }
                x = vp.x;
                y = vp.y;
                width = vp.width;
                height = vp.height;
            }
            if (width > 0 && height > 0)
            {
                SetStretchBltMode(dc, COLORONCOLOR);
                (void)StretchDIBits(dc, x, y, width, height,
                    0, 0, 320, 200, app->bgra, &app->bitmap,
                    DIB_RGB_COLORS, SRCCOPY);
                if (app->batTimingEnabled)
                    paint_bat_timing(dc, app, x, y, width, height);
                if (app->captionActive)
                    ++app->captionPresentCount;
            }
        }
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_DESTROY:
        KillTimer(hwnd, 1u); KillTimer(hwnd, 2u); KillTimer(hwnd, 3u); KillTimer(hwnd, 4u); KillTimer(hwnd, 5u);
        if (app != NULL)
            close_presentation_timer(app);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, message, wparam, lparam);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous,
                    PWSTR commandLine, int show)
{
    wchar_t **args;
    int argc = 0;
    ResourceDirectory directory;
    CeimGSResourceError resourceError;
    CeimGSGameStatus gameStatus;
    CeimGSApp *app;
    WNDCLASSEXW cls;
    HWND hwnd;
    unsigned startupMaximized, startupScale;
    MSG msg;
    RECT rect;
    int result = 0;


    (void)previous;
    (void)commandLine;

    args = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (args == NULL)
        return 2;
    if (argc != 1 && argc != 2)
    {
        MessageBoxW(NULL,
            L"Usage: " CEIMGS_APP_TITLE L".exe [original resource directory]",
            CEIMGS_APP_TITLE, MB_OK | MB_ICONERROR);
        LocalFree(args);
        return 2;
    }

    {
        const wchar_t *requested = argc == 2 ? args[1] : L".";
        size_t count = wcslen(requested);
        if (count >= sizeof(directory.root) / sizeof(directory.root[0]))
        {
            LocalFree(args);
            return 2;
        }
        memcpy(directory.root, requested, (count + 1u)*sizeof(wchar_t));
    }
    directory.lastError = ERROR_SUCCESS;

    app = (CeimGSApp *)calloc(1u, sizeof(*app));
    if (app == NULL)
        { LocalFree(args); return 4; }

    /* Development-only timing trace: off unless explicitly requested. */
    {
        wchar_t flag[2] = {0};
        DWORD length = GetEnvironmentVariableW(L"CEIMGS_TRACE_BAT_TIMING", flag, 2u);
        app->batTimingEnabled = CeimGS_BatTimingRequested(length, flag[0]);
        length = GetEnvironmentVariableW(L"CEIMGS_TRACE_HOST", flag, 2u);
        app->hostTraceEnabled = (length == 1u && flag[0] == L'1');
    }

    gameStatus = CeimGS_GameStartOriginal(&app->game, load_resource_file,
                                          &directory, &resourceError);
    if (gameStatus != CEIMGS_GAME_OK)
    {
        wchar_t message[1024];
        const char *failed = resourceError.path != NULL ? resourceError.path : "(allocation/title)";
        (void)swprintf(message, sizeof(message) / sizeof(message[0]),
            L"Original resource startup failed: %hs\nResource status: %u; owner: %u; Windows: %lu.\n"
            L"Supply a directory containing the original RASTAN and MAPS folders.",
            failed, (unsigned)resourceError.status, resourceError.ownerStatus,
            (unsigned long)directory.lastError);
        MessageBoxW(NULL, message, CEIMGS_APP_TITLE L" - original resource failure", MB_OK | MB_ICONERROR);
        LocalFree(args);
        CeimGS_GameShutdown(&app->game);
        free(app);
        return 5;
    }
    CeimGS_GameSetHighScoreWriter(&app->game, save_game_file, &directory);
    load_settings(app, &directory);
    if (app->game.highScoreLoadResult == CEIMGS_HIGHSCORE_INVALID)
        MessageBoxW(NULL, L"RASTAN/HIGHSCORES has an invalid checksum or length. "
            L"The original built-in leaderboard was kept; no file was overwritten.",
            CEIMGS_APP_TITLE L" - high scores", MB_OK | MB_ICONWARNING);
    LocalFree(args);
    if (Rastan_WinDecodeShr320Bgra(app->game.visibleE1,
        sizeof(app->game.visibleE1), app->bgra, sizeof(app->bgra), 320u * 4u) != RASTAN_WIN_SHR_DECODE_OK) {
        MessageBoxW(NULL, L"Original title SHR decoding failed.", CEIMGS_APP_TITLE, MB_OK | MB_ICONERROR);
        CeimGS_GameShutdown(&app->game);
        free(app);
        return 5;
    }

    memset(&app->bitmap, 0, sizeof(app->bitmap));
    app->bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    app->bitmap.bmiHeader.biWidth = 320;
    app->bitmap.bmiHeader.biHeight = -200;
    app->bitmap.bmiHeader.biPlanes = 1;
    app->bitmap.bmiHeader.biBitCount = 32;
    app->bitmap.bmiHeader.biCompression = BI_RGB;

    memset(&cls, 0, sizeof(cls));
    cls.cbSize = sizeof(cls);
    cls.lpfnWndProc = rastan_wndproc;
    cls.hInstance = instance;
    #ifdef CEIMGS_HAS_ICON
    cls.hIcon = (HICON)LoadImageW(instance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED);
    cls.hIconSm = (HICON)LoadImageW(instance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    #endif
    cls.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    cls.lpszClassName = L"CeimGSProductionWindow";
    if (RegisterClassExW(&cls) == 0)
    {
        CeimGS_GameShutdown(&app->game);
        free(app);
        return 6;
    }

    app->captionEpochMs = GetTickCount64();
    if (!QueryPerformanceFrequency(&app->captionFrequency) ||
       !QueryPerformanceCounter(&app->captionEpochCounter))
        app->captionFrequency.QuadPart = 0;

    /* Bound a persisted tier before constructing the startup rectangle.
     * The default window is placed on the primary work area, then the
     * existing post-creation monitor-aware sizing owner clamps it again. */
    {
        RECT work, chrome = {0, 0, 320, 200};
        int maximum = 1;
        if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0) &&
           AdjustWindowRectEx(&chrome, WS_OVERLAPPEDWINDOW, FALSE, 0)) {
            maximum = CeimGS_WindowedFitScale(
                (int)(work.right - work.left)-(int)(chrome.right - chrome.left)+320,
                (int)(work.bottom - work.top)-(int)(chrome.bottom - chrome.top)+200);
            if (maximum < 1)
                maximum = 1;
        }
        startupScale = app->selectedScale > (unsigned)maximum ? (unsigned)maximum : app->selectedScale;
    }
    rect.left = 0;
    rect.top = 0;
    rect.right = (LONG)(320u*startupScale);
    rect.bottom = (LONG)(200u*startupScale);
    if (!AdjustWindowRectEx(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0))
    {
        CeimGS_GameShutdown(&app->game);
        free(app);
        return 7;
    }

    startupMaximized = app->windowedMaximized;
    hwnd = CreateWindowExW(0, L"CeimGSProductionWindow", CEIMGS_APP_TITLE,
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
        rect.right - rect.left, rect.bottom - rect.top,
        NULL, NULL, instance, app);
    if (hwnd == NULL)
    {
        CeimGS_GameShutdown(&app->game);
        free(app);
        return 8;
    }
    ShowWindow(hwnd, startupMaximized ? SW_SHOWMAXIMIZED : show);
    ensure_windowed_client(hwnd, app);
    apply_dark_caption(hwnd, app, "startup");
    measure_native_ticker(hwnd, app);
    if (app->hostTraceEnabled)
    {
        FILE *file = open_log_append("CeimGS-caption.txt");
        if (file != NULL)
        {
            fprintf(file, "native_scroll spacer_px=%u cycle_px=%u\n",
                    app->captionNativeSpacerPixels,
                    app->captionNativeEdges[CEIMGS_TICKER_CHARS]);
            fclose(file);
        }
    }
    start_encounter_trace(hwnd, app);
    start_warrior_trace(hwnd, app);
    app->captionReady = 1;
    if (app->startFullscreen && !toggle_fullscreen(hwnd, app))
        MessageBoxW(hwnd, L"Could not restore fullscreen mode.", CEIMGS_APP_TITLE, MB_OK | MB_ICONWARNING);
    sync_caption_timer(hwnd, app);
    UpdateWindow(hwnd);
    start_music(hwnd, app);
    app->frontendLastMs = GetTickCount64();
    if (SetTimer(hwnd, 1u, CEIMGS_FRONTEND_TICK_MS, NULL) == 0u ||
       SetTimer(hwnd, 2u, 10u, NULL) == 0u || !ensure_presentation(hwnd, app))
        runtime_failure(hwnd, app);

    /* Original mode retains GetMessage and the old WM_TIMER presentation.
     * Enhanced mode waits for messages or a separate one-shot deadline.
     * Drain queued native input/game/audio messages before presenting; never
     * replay missed graphics frames or advance the simulation from here. */
    for (;;)
    {
        if (app->presentationTimer != NULL)
        {
            if (!PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
            {
                DWORD wait = MsgWaitForMultipleObjectsEx(1u, &app->presentationTimer,
                    INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
                if (wait == WAIT_OBJECT_0 + 1u)
                    continue;
                if (wait == WAIT_OBJECT_0)
                {
                    if (CeimGS_PresentationClockDue(&app->presentationClock, ticker_elapsed_us(app)) &&
                       app->running && !app->game.paused && !IsIconic(hwnd)) {
                        if (!refresh_frame(hwnd, app))
                        {
                            runtime_failure(hwnd, app);
                            continue;
                        }
                    }
                    if (app->presentationTimer != NULL && !arm_presentation_timer(app) &&
                       !fallback_presentation(hwnd, app))runtime_failure(hwnd, app);
                    continue;
                }
                if (!fallback_presentation(hwnd, app))
                    runtime_failure(hwnd, app);
                continue;
            }
            if (msg.message == WM_QUIT)
                break;
        }
        else
        {
            BOOL got = GetMessageW(&msg, NULL, 0, 0);
            if (got == 0)
                break;
            if (got == -1)
            {
                result = 9;
                break;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    close_presentation_timer(app);

    if (result != 0 && IsWindow(hwnd))
        DestroyWindow(hwnd);
    close_encounter_trace(app);
    close_warrior_trace(app);
    stop_music(app);
    if (result == 0)
        save_settings(app, &directory);
    CeimGS_GameShutdown(&app->game);
    free(app);
    return result;
}


