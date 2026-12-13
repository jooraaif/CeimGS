/*
 CeimGS - Production game lifecycle

 Coordinate session startup, frontend transitions, gameplay and presentation.
 See LEGAL.md for copyright and licensing information.
*/

#include "game.h"
#include "progression/rastan_checkpoints.h"

#include <string.h>
#include <stdio.h>

#include "rastan_title_presenter.h"
#include "rastan_text_renderer.h"
#include "rastan_pause.h"

static uint8_t ready_read(uint32_t address, void *user)
{
    CeimGSGame *g = user;
    if ((address >> 16u) == 2u)
        return g->resources->resident02[address & 65535u];
    return g->visibleE1[address & 65535u];
}

static void ready_write(uint32_t address, uint8_t value, void *user)
{
    CeimGSGame *g = user;
    if ((address >> 16u) == 1u)
        g->visibleE1[address & 65535u] = value;
}

static int ready_text(CeimGSGame *g, const uint8_t *counted, size_t n, uint16_t x, uint16_t y)
{
    RastanTextRendererIo io = {ready_read, ready_write, g};
    uint8_t saved[64];
    int ok;
    if (n > sizeof(saved))
        return 0;
    memcpy(saved, g->resources->resident02 + 0xD194u, sizeof(saved));
    memcpy(g->resources->resident02 + 0xD194u, counted, n);
    ok = Rastan_TextRenderCounted(&io, 0xD194u, &x, y, 0xFFFFu);
    memcpy(g->resources->resident02 + 0xD194u, saved, sizeof(saved));
    return ok;
}


CeimGSGameStatus CeimGS_GameStartTitle(
    CeimGSGame *game, const uint8_t *titlePacked, size_t titleBytes)
{
    RastanTitlePresenterBinding title;

    if (game == NULL || titlePacked == NULL || titleBytes == 0u)
        return CEIMGS_GAME_INVALID_ARGUMENT;

    memset(game, 0, sizeof(*game));
    Rastan_HighScoreInitCommercialDefaults(&game->highScores);

    title.c068 = &game->c068;
    title.titlePacked = titlePacked;
    title.titlePackedAvailableBytes = titleBytes;
    title.shadowPage = game->titleShadow;
    title.shadowPageBytes = sizeof(game->titleShadow);
    title.visiblePage = game->visibleE1 + 0x2000u;
    title.visiblePageBytes = 0x8000u;

    if (Rastan_TitlePresent06E9(&game->frontend.c035, &title) !=
        RAST_TITLE_PRESENTER_OK)
        return CEIMGS_GAME_TITLE_DECODE_FAILED;

    /* Windows keyboard is provided by the platform layer, not a fake paddle.
     * The original J/K device policy remains in the commercial frontend owner. */
    game->frontend.inputDeviceOffset = RAST_FRONTEND_INPUT_KEYBOARD;
    Rastan_FrontendRepeatEntry(&game->frontend);
    game->initialized = 1u;
    return CEIMGS_GAME_OK;
}

CeimGSGameStatus CeimGS_GameMenuKey(
    CeimGSGame *game, uint8_t appleHighBitKey)
{
    RastanFrontendMenuInput input;
    RastanFrontendMenuResult result;

    if (game == NULL || game->initialized == 0u)
        return CEIMGS_GAME_INVALID_ARGUMENT;

    memset(&input, 0, sizeof(input));
    input.keyboardPending = true;
    input.keyboardByte = appleHighBitKey;
    result = Rastan_FrontendApplyMenuInput(&game->frontend, &input);

    if (result == RAST_FRONTEND_MENU_DEVICE_CHANGED && game->resources != NULL)
    {
        if (!CeimGS_AttractMenu(game))
            return CEIMGS_GAME_FRONTEND_INVALID;
    }
    if (result == RAST_FRONTEND_MENU_START)
    {
        if (!Rastan_FrontendPatchControlTarget(&game->frontend))
            return CEIMGS_GAME_FRONTEND_INVALID;
        /* The platform now requests the real persistent session after selection. */
        return CEIMGS_GAME_SESSION_NOT_CONNECTED;
    }

    return CEIMGS_GAME_OK;
}

const uint8_t *CeimGS_GameVisibleE1(const CeimGSGame *game)
{
    return game != NULL && game->initialized ? game->visibleE1 : NULL;
}


CeimGSGameStatus CeimGS_GameStartOriginal(CeimGSGame *game,
    CeimGSReadResource read, void *user, CeimGSResourceError *error)
{
    CeimGSResources *resources;
    CeimGSGameStatus status;
    if (game == NULL || read == NULL)
        return CEIMGS_GAME_INVALID_ARGUMENT;
    /* A fresh game object is required; shutdown owns successful allocations. */
    memset(game, 0, sizeof(*game));
    resources = CeimGS_LoadResources(read, user, error);
    if (resources == NULL)
        return CEIMGS_GAME_RESOURCE_FAILED;
    status = CeimGS_GameStartTitle(game, resources->title, sizeof(resources->title));
    if (status != CEIMGS_GAME_OK)
    {
        CeimGS_FreeResources(resources);
        return status;
    }
    game->resources = resources;
    /* RASTAN.SYSTEM $2460 nonfatal HIGHSCORES load and RASTAN1 $1216. */
    game->highScoreLoadResult = CeimGS_HighScoreTryLoad(&game->highScores, read, user);
    if (!CeimGS_AttractBegin(game))
        return CEIMGS_GAME_FRONTEND_INVALID;
    return CEIMGS_GAME_OK;
}

void CeimGS_GameSetHighScoreWriter(CeimGSGame *game,
    CeimGSWriteHighScore write, void *user)
{
    if (game == NULL)
        return;
    game->writeHighScore = write;
    game->highScoreWriteUser = user;
}

int CeimGS_GameSaveHighScores(CeimGSGame *game)
{
    if (game == NULL || !game->initialized)
        return 0;
    if (!CeimGS_HighScoreSave(&game->highScores, game->writeHighScore,
                                 game->highScoreWriteUser)) {
        game->highScoreWriteFailed = 1u;
        return 0;
    }
    game->highScoreWriteFailed = 0u;
    return 1;
}

/* Explicit host abandon: preserve resources/settings/high-score table, release
 * the current session without inventing a death or submitting a final score. */
int CeimGS_GameQuitToTitle(CeimGSGame *g)
{
    if (!g || !g->resources)
        return 0;
    CeimGS_PlayDestroy(g->play);
    g->play = NULL;
    CeimGS_DestroySession(g->session);
    g->session = NULL;
    g->paused = 0u;
    g->readyMsRemaining = 0u;
    g->demoActive = 0u;
    g->sessionEnded = 1u;
    g->frontend.dpC0 = 0xFFFFu;
    return CeimGS_AttractBegin(g);
}
/* Released $1F2C-$1F62: terminal phase12 returns from $230B, then
 * jumps to $1905, reaching $073C GAME OVER and $1241 score qualification.
 * Reuse the production presenter without routing through a synthetic death
 * or a gameplay respawn. Preserve phase12 for the Chronicle's ALL label. */
static int complete_game(CeimGSGame *g)
{
    if (!CeimGS_AttractGameOver(g))
        return 0;
    g->sessionEnded = 1u;
    return 1;
}

int CeimGS_GameCanSkipEnding(const CeimGSGame *g)
{
    return g != NULL && g->play != NULL && g->session != NULL &&
        !g->sessionEnded && !g->paused && !g->demoActive &&
        g->session->newGame.phaseIndex == 12u &&
        (g->play->outro != NULL || g->play->roundIntroPending ||
         g->play->roundIntroActive);
}

int CeimGS_GameSkipEnding(CeimGSGame *g)
{
    if (!CeimGS_GameCanSkipEnding(g))
        return 0;
    CeimGSPlay *p = g->play;
    /* Destroy restores the saved END music/SFX enable words. */
    CeimGS_OutroDestroy(p->outro); p->outro = NULL; p->outroPlayed = 1u;
    p->roundIntroPending = 0;
    p->roundIntroActive = 0;
    p->roundIntroAudioDone = 0;
    p->roundIntroDelay = 0u;
    p->session->audioSequenceOverride = 0u;
    p->session->resources->artE0[0xC035u] &= 0xE7u;
    p->gameCompletePending = 1u;
    return complete_game(g);
}

/* PAUSED is ART bitmap lettering, not the general narrative font. Retain
 * its exact A/U/D strokes and extend the seven-row, double-stroke style for
 * Windows-only quit questions; never alter original commercial ART. */
static const uint8_t quitGlyphs[][7] = {
    {62,99,99,99,107,102,61}, /* Q */
    {99,99,99,99,99,99,62},   /* U: exact PAUSED */
    {126,24,24,24,24,24,126},/* I */
    {127,24,24,24,24,24,24}, /* T */
    {62,99,96,111,99,99,62}, /* G */
    {28,54,99,99,127,99,99}, /* A: exact PAUSED */
    {99,119,127,107,99,99,99},/* M */
    {127,96,96,126,96,96,127},/* E */
    {62,99,3,14,24,0,24},    /* ? */
    {99,99,54,28,24,24,24},  /* Y */
    {3,6,12,24,48,96,64},    /* / */
    {99,115,123,111,103,99,99},/* N */
    {0,0,0,127,0,0,0},         /* - */
    {126,99,99,126,108,102,99},/* R */
    {62,99,99,99,99,99,62},   /* O */
    {96,96,96,96,96,96,127},  /* L */
    {99,54,28,8,28,54,99},    /* X */
    {99,99,99,107,127,119,99},/* W */
    {124,102,99,99,99,102,124},/* D: exact PAUSED */
    {62,99,96,62,3,99,62},    /* S */
    {62,99,96,96,96,99,62}    /* C */,
    {99,99,99,127,99,99,99}   /* H: matching double-stroke style */,
    {127,96,96,126,96,96,96}, /* F */
    {0,24,24,0,24,24,0}, /* : */
    {0,24,24,127,24,24,0}, /* + */
    {64,96,48,24,48,96,64}, /* > */
    {126,99,99,126,99,99,126}, /* B */
    {99,102,108,120,108,102,99}, /* K */
    {126,99,99,126,96,96,96}, /* P */
    {28,60,28,28,28,28,127}, /* 1 */
    {62,99,3,14,56,96,127}, /* 2 */
    {126,3,3,30,3,3,126}, /* 3 */
    {14,30,54,102,127,6,6}, /* 4 */
    {127,96,96,126,3,99,62}, /* 5 */
    {30,48,96,126,99,99,62}, /* 6 */
    {31,6,6,6,102,102,60}, /* J */
    {99,99,99,99,54,54,28}, /* V */
    {127,3,6,12,24,48,127}, /* Z */
    {127,3,6,12,24,24,24}, /* 7 */
    {62,99,99,62,99,99,62}, /* 8 */
    {62,99,99,63,3,6,60}, /* 9 */
    {62,99,103,107,115,99,62}, /* 0 */
    {12,24,48,48,48,24,12}, /* ( */
    {48,24,12,12,12,24,48} /* ) */
};
static uint8_t quit_pixel(const uint8_t *row, unsigned x)
{ return (uint8_t)((row[x / 2u] >> (x & 1u ? 0u : 4u)) & 15u); }
static void quit_put(uint8_t *page, unsigned x, unsigned y, uint8_t color)
{
    uint8_t *p = page + 0x2000u + y * 160u + x / 2u;
    if (x & 1u)
        *p = (uint8_t)((*p & 0xF0u) | color);
    else
        *p = (uint8_t)((*p & 15u) | (color << 4u));
}
/* The short original-style question retains its 20-row PAUSED frame.
 * The gameplay choice panel extends it vertically: original top/bottom
 * artwork stays intact, and only its blank middle row is repeated. */
static void quit_frame(CeimGSGame *g, uint8_t *page, unsigned left,
                       unsigned top, unsigned width, unsigned height)
{
    for (unsigned y = 0u; y < height; ++y)
    {
        unsigned sy = y;
        if (height > 20u)
        {
            if (y < 6u)
                sy = y;
            else if (y >= height - 6u)
                sy = 20u - (height - y);
            else
                sy = 9u;
        }
        const uint8_t *art = g->resources->artE0 + 0x7D00u + sy * 64u;
        for (unsigned x = 0u; x < width; ++x)
        {
            unsigned sx = x < 7u ? x : (x >= width - 9u ? 64u - (width - x) : 6u);
            /* Opaque host panel; do not inherit scene pixels through the ART mask. */
            uint8_t old = 0u;
            quit_put(page, left + x, top + y,
                     (uint8_t)((old & quit_pixel(art + 32u, sx)) | quit_pixel(art, sx)));
        }
    }
}

static int quit_text(uint8_t *page, const char *string, unsigned x, unsigned y)
{
    static const char letters[] = "QUITGAME?Y/N-ROLXWDSCHF:+>BKP123456JVZ7890()";
    _Static_assert(sizeof(quitGlyphs) / sizeof(quitGlyphs[0]) == sizeof(letters)-1u,
                   "quit glyph alphabet and bitmap table must match");
    for (unsigned i = 0u; string[i]; ++i)
    {
        const char *ch = strchr(letters, string[i]);
        if (string[i] == ' ')
            continue;
        if (!ch)
            return 0;
        for (unsigned row = 0u; row < 7u; ++row)
            for (unsigned px = 0u; px < 7u; ++px)
                if (quitGlyphs[ch - letters][row] & (1u << (6u - px)))
                    quit_put(page, x + i * 8u + px, y + row, 15u);
    }
    return 1;
}
typedef struct HostPanelRect {unsigned left, top, width, height; } HostPanelRect;
static HostPanelRect host_panel_rect(CeimGSHostPanel panel)
{
    HostPanelRect r = {0u, 0u, 0u, 0u};
    switch (panel)
    {
    case CEIMGS_PANEL_PAUSE:
        r = (HostPanelRect){
            ((RASTAN_PAUSE_SCREEN_START - 0x2000u) % 160u) * 2u,
            (RASTAN_PAUSE_SCREEN_START - 0x2000u) / 160u,
            RASTAN_PAUSE_SCREEN_ROW_BYTES * 2u,
            RASTAN_PAUSE_SCREEN_ROWS}; break;
    case CEIMGS_PANEL_QUIT: r = (HostPanelRect){64u, 74u, 192u, 52u}; break;
    case CEIMGS_PANEL_QUIT_CHOICES: r = (HostPanelRect){96u, 64u, 128u, 72u}; break;
    case CEIMGS_PANEL_SOUND: r = (HostPanelRect){48u, 48u, 224u, 104u}; break;
    case CEIMGS_PANEL_PRESENTATION: r = (HostPanelRect){48u, 56u, 224u, 88u}; break;
    case CEIMGS_PANEL_GAMEPLAY: r = (HostPanelRect){48u, 56u, 224u, 88u}; break;
    case CEIMGS_PANEL_CAMERA: r = (HostPanelRect){72u, 24u, 176u, 20u}; break;
    case CEIMGS_PANEL_AUTOFIRE:
    case CEIMGS_PANEL_TICKER: r = (HostPanelRect){72u, 24u, 176u, 20u}; break;
    case CEIMGS_PANEL_HELP: r = (HostPanelRect){48u, 8u, 224u, 184u}; break;
    case CEIMGS_PANEL_SCALE: r = (HostPanelRect){16u, 24u, 288u, 20u}; break;
    case CEIMGS_PANEL_KEYBOARD: r = (HostPanelRect){32u, 16u, 256u, 168u}; break;
    case CEIMGS_PANEL_JOYSTICK: r = (HostPanelRect){32u, 24u, 256u, 152u}; break;
    case CEIMGS_PANEL_CHEATS: r = (HostPanelRect){48u, 40u, 224u, 120u}; break;
    default: break;
    }
    return r;
}

static int host_panel_lines(CeimGSGame *g, uint8_t *page, CeimGSHostPanel panel,
                            const char *const *lines, unsigned count)
{
    HostPanelRect r = host_panel_rect(panel);
    /* All twelve shortcuts fit the original help rectangle at 14-pixel spacing. */
    const unsigned rowStep = panel == CEIMGS_PANEL_HELP ? 14u : 16u;
    if (!g || !g->resources || !page || r.width < 16u || r.height < 20u ||
       count == 0u || 7u + (count - 1u)*rowStep + 7u > r.height - 6u)return 0;
    quit_frame(g, page, r.left, r.top, r.width, r.height);
    for (unsigned i = 0u; i < count; ++i)
    {
        unsigned n = (unsigned)strlen(lines[i]);
        if (n * 8u > r.width - 16u || !quit_text(page, lines[i], (320u - n * 8u) / 2u, r.top + 7u + i*rowStep))
            return 0;
    }
    return 1;
}

int CeimGS_GameQuitOverlay(CeimGSGame *g, uint8_t page[65536])
{
    static const char *const lines[] = {"QUIT GAME?", "(Y)ES / (N)O"};
    return host_panel_lines(g, page, CEIMGS_PANEL_QUIT, lines, 2u);
}

int CeimGS_GameQuitChoicesOverlay(CeimGSGame *g, uint8_t page[65536])
{
    static const char *const lines[] = {"QUIT GAME ?", "(T)ITLE", "(W)INDOWS", "(R)ETURN"};
    return host_panel_lines(g, page, CEIMGS_PANEL_QUIT_CHOICES, lines, 4u);
}

static int volume_row(uint8_t *page, unsigned y, const char *label, unsigned level, int selected)
{
    if (level > 10u)
        level = 10u;
    if (selected && !quit_text(page, ">", 56u, y))
        return 0;
    if (!quit_text(page, label, 68u, y) || !quit_text(page, "-", 120u, y) ||
       !quit_text(page, "+", 244u, y))return 0;
    for (unsigned i = 0u; i < 10u; ++i)
        for (unsigned dy = 0u; dy < 7u; ++dy)
            for (unsigned dx = 0u; dx < 7u; ++dx)
                quit_put(page, 136u + i * 10u + dx, y + dy,
                    (uint8_t)((i < level || dx == 0u || dx == 6u || dy == 0u || dy == 6u) ? 15u : 0u));
    return 1;
}

int CeimGS_GameSoundOverlay(CeimGSGame *g, uint8_t page[65536], int enhanced, unsigned selected, unsigned music, unsigned sfx)
{
    const char *const lines[] = {"SOUND", enhanced ? "CURRENT - ENHANCED" : "CURRENT - ORIGINAL",
        "O - ORIGINAL MONO", "E - ENHANCED STEREO"};
    if (!host_panel_lines(g, page, CEIMGS_PANEL_SOUND, lines, 4u))
        return 0;
    return volume_row(page, 119u, "MUSIC", music, selected == 0u) &&
           volume_row(page, 135u, "SFX", sfx, selected != 0u);
}

int CeimGS_GameCameraOverlay(CeimGSGame *g, uint8_t page[65536], int smooth)
{
    const char *const lines[] = {smooth ? "CAMERA: SMOOTH" : "CAMERA: ORIGINAL"};
    return host_panel_lines(g, page, CEIMGS_PANEL_CAMERA, lines, 1u);
}

int CeimGS_GameAutoFireOverlay(CeimGSGame *g, uint8_t page[65536], int enabled)
{
    const char *const lines[] = {enabled ? "AUTO-FIRE: ON" : "AUTO-FIRE: OFF"};
    return host_panel_lines(g, page, CEIMGS_PANEL_AUTOFIRE, lines, 1u);
}

int CeimGS_GameTickerOverlay(CeimGSGame *g, uint8_t page[65536], int enabled)
{
    const char *const lines[] = {enabled ? "TICKER: ON" : "TICKER: OFF"};
    return host_panel_lines(g, page, CEIMGS_PANEL_TICKER, lines, 1u);
}

int CeimGS_GameScaleOverlay(CeimGSGame *g, uint8_t page[65536], unsigned scale)
{
    char message[35];
    const char *const lines[] = {message};
    int n;
    if (scale == 0u || scale > 0x7FFFFFFFu / 320u)
        return 0;
    n = snprintf(message, sizeof(message), "SCALE: %uX %uX%u", scale, 320u*scale, 200u*scale);
    if (n < 0 || (size_t)n >= sizeof(message))
        return 0;
    return host_panel_lines(g, page, CEIMGS_PANEL_SCALE, lines, 1u);
}

int CeimGS_GamePresentationOverlay(CeimGSGame *g, uint8_t page[65536], int enhanced, int water)
{
    const char *const lines[] = {"PRESENTATION", enhanced ? "CURRENT - ENHANCED" : "CURRENT - ORIGINAL",
        "O - ORIGINAL 40 FPS", "E - ENHANCED 60 FPS", water ? "W - ANIMATED WATER ON" : "W - ANIMATED WATER OFF"};
    return host_panel_lines(g, page, CEIMGS_PANEL_PRESENTATION, lines, 5u);
}

void CeimGS_GameSetGameplayEnhanced(CeimGSGame *g, unsigned enhanced)
{
    if (!g || enhanced > 1u)
        return;
    g->gameplayEnhanced = enhanced;
    /* The modal host calls this between simulation updates. No level,
     * player or RNG is reset by a mode change. Reconcile any committed
     * enhanced motion to a valid native state before clearing its owner. */
    if (g->play && !g->sessionEnded)
    {
        const CeimGSGameplayMode old = g->play->gameplayMode;
        g->play->gameplayMode = CeimGS_GameplayModeForSession(enhanced,
            g->demoActive || g->play->demoActive);
        if (old != g->play->gameplayMode)
        {
            /* A cliff launch has a different native rise exit. Reconcile
             * it to a normal fall before discarding its optional owner. */
            const unsigned limit = Rastan_DcbHighWaterCount();
            for (unsigned slot = 1u; slot < limit && slot < CEIMGS_WING_ACTOR_SLOTS; ++slot)
            {
                const RastanDcbIndex d = (RastanDcbIndex)(slot * 2u);
                RastanDcbView v = Rastan_DcbRead(d);
                const CeimGSGroundWarriorActor *a = &g->play->greenActors[slot];
                if (v.timer == a->timer && CeimGS_GroundWarriorReconcileCliffRise(a, &v))
                    Rastan_DcbWrite(d, &v);
            }
            memset(g->play->wingedActors, 0, sizeof(g->play->wingedActors));
            memset(g->play->harpieActors, 0, sizeof(g->play->harpieActors));
            memset(g->play->greenActors, 0, sizeof(g->play->greenActors));
            memset(g->play->swordActors, 0, sizeof(g->play->swordActors));
            memset(g->play->skeletonActors, 0, sizeof(g->play->skeletonActors));
            memset(g->play->serpentActors, 0, sizeof(g->play->serpentActors));
            memset(g->play->goatActors, 0, sizeof(g->play->goatActors));
            memset(g->play->kemmlerActors, 0, sizeof(g->play->kemmlerActors));
            memset(g->play->mantisActors, 0, sizeof(g->play->mantisActors));
        }
        if (g->play->gameplayMode == CEIMGS_GAMEPLAY_ENHANCED)
            g->play->enhancedRulesUsed = 1u;
    }
}

int CeimGS_GameGameplayOverlay(CeimGSGame *g, uint8_t page[65536])
{
    if (!g)
        return 0;
    const char *active = g->gameplayEnhanced ? "ACTIVE - ENHANCED" : "ACTIVE - ORIGINAL";
    unsigned noRank = g->gameplayEnhanced;
    if (g->play && !g->sessionEnded)
    {
        if (g->demoActive || g->play->demoActive)
        {
            active = "DEMO - ORIGINAL";
            noRank = 1u;
        }
        else
        {
            active = g->play->gameplayMode == CEIMGS_GAMEPLAY_ENHANCED ?
                "ACTIVE - ENHANCED":"ACTIVE - ORIGINAL";
            noRank = g->play->enhancedRulesUsed;
        }
    }
    const char *const lines[] = {"GAMEPLAY", active,
        "O - ORIGINAL", "E - ENHANCED", noRank ? "ENHANCED SCORE MARK" : "ORIGINAL SCORES"};
    return host_panel_lines(g, page, CEIMGS_PANEL_GAMEPLAY, lines, 5u);
}

int CeimGS_GameHelpOverlay(CeimGSGame *g, uint8_t page[65536])
{
    static const char *const lines[] = {"FUNCTION KEYS", "F1 - HELP", "F2 - KEYBOARD",
        "F3 - JOYSTICK", "F4 - SOUND", "F5 - CHEATS", "F6 - GAMEPLAY",
        "F7 - TICKER", "F8 - AUTO-FIRE", "F9/F10 - SCALE DOWN/UP",
        "F11 - CAMERA", "F12 - PRESENTATION"};
    return host_panel_lines(g, page, CEIMGS_PANEL_HELP, lines,
                            (unsigned)(sizeof(lines) / sizeof(lines[0])));
}

int CeimGS_GameKeyboardOverlay(CeimGSGame *g, uint8_t page[65536])
{
    static const char *const lines[] = {"KEYBOARD", "SELECT - K", "MOVE - ARROWS / WASD",
        "JUMP - SPACE", "ATTACK - CTRL / Z", "1 / 2 - START GAME", "5 - COIN",
        "P - PAUSE   M - MUSIC", "ESC - QUIT", "ALT+ENTER - FULLSCREEN"};
    return host_panel_lines(g, page, CEIMGS_PANEL_KEYBOARD, lines, 10u);
}

int CeimGS_GameJoystickOverlay(CeimGSGame *g, uint8_t page[65536], int swap)
{
    const char *const lines[] = {"JOYSTICK", "SELECT - J / ANY BUTTON",
        "MOVE - STICK / D-PAD", swap ? "BUTTON 1 - JUMP" : "BUTTON 1 - ATTACK",
        swap ? "BUTTON 2 - ATTACK" : "BUTTON 2 - JUMP",
        "BUTTON 3 - START / PAUSE", "BUTTON 4 - QUIT / CANCEL", "QUIT MENU - B3 TITLE / YES",
        "S - SWAP ATTACK / JUMP"};
    return host_panel_lines(g, page, CEIMGS_PANEL_JOYSTICK, lines, 9u);
}

int CeimGS_GameCheatsOverlay(CeimGSGame *g, uint8_t page[65536])
{
    static const char *const lines[] = {"CHEATS", "TYPE DURING PLAY", "DEATHDEFIER",
        "INVULNERABILITY", "LEAPFROGGER", "SKIP SUBLEVEL", "SFX CONFIRMS SUCCESS"};
    return host_panel_lines(g, page, CEIMGS_PANEL_CHEATS, lines, 7u);
}

void CeimGS_GameHostPanelBgra(const CeimGSGame *g, const uint8_t page[65536], uint8_t bgra[320u * 200u * 4u], CeimGSHostPanel panel)
{
    /* Canonical PAUSED colours: the first gameplay checkpoint publishes
     * its original 32-byte palette to bank E1 $9E20. PAUSED occupies
     * gameplay rows 90..109 (SCB palette 1). Use those resource bytes
     * for the host panels even on title/throne-room scenes. */
    const uint8_t *colors;
    if (!g || !g->resources || !page || !bgra)
        return;
    colors = g->resources->resident02 + g_rastanCheckpoints[0].palettePtr;
    HostPanelRect r = host_panel_rect(panel);
    for (unsigned y = r.top; y < r.top + r.height; ++y)
        for (unsigned x = r.left; x < r.left + r.width; ++x)
        {
            /* The original PAUSED artwork is masked, unlike opaque host
             * panels. Preserve fully transparent pixels in the scene palette. */
            if (panel == CEIMGS_PANEL_PAUSE)
            {
                const uint8_t *art = g->resources->artE0 + 0x7D00u+
                    (y - r.top)*RASTAN_PAUSE_ART_ROW_BYTES;
                unsigned ax = x - r.left;
                if (quit_pixel(art + RASTAN_PAUSE_ART_OR_BYTES, ax) == 15u &&
                   quit_pixel(art, ax) == 0u)continue;
            }
            unsigned index = quit_pixel(page + 0x2000u + y * 160u, x) * 2u;
            uint16_t rgb = (uint16_t)(colors[index] | ((uint16_t)colors[index + 1u] << 8u));
            uint8_t *p = bgra + (y * 320u + x) * 4u;
            p[0] = (uint8_t)((rgb & 15u) * 17u);
            p[1] = (uint8_t)(((rgb >> 4u) & 15u) * 17u);
            p[2] = (uint8_t)(((rgb >> 8u) & 15u) * 17u);
            p[3] = 255u;
        }
}

void CeimGS_GameShutdown(CeimGSGame *game)
{
    if (game == NULL)
        return;
    game->paused = 0u;
    game->readyMsRemaining = 0u;
    game->sessionEnded = 0u;
    game->demoActive = 0u;
    CeimGS_PlayDestroy(game->play);
    game->play = NULL;
    CeimGS_DestroySession(game->session);
    game->session = NULL;
    CeimGS_FreeResources(game->resources);
    game->resources = NULL;
    game->initialized = 0u;
}

static CeimGSGameStatus prepare_session(CeimGSGame *game,
    const RastanRngReadTimeHex *clock, int demo)
{
    if (game == NULL || !game->initialized || game->resources == NULL || clock == NULL)
        return CEIMGS_GAME_INVALID_ARGUMENT;
    /* Windows supplies keyboard or native joystick bits through one sampled
     * paddle/button ABI; selecting J no longer blocks production entry. */
    if (!demo && game->frontend.inputDeviceOffset != RAST_FRONTEND_INPUT_KEYBOARD &&
       game->frontend.inputDeviceOffset != RAST_FRONTEND_INPUT_JOYSTICK)
        return CEIMGS_GAME_INPUT_UNAVAILABLE;
    game->paused = 0u;
    game->readyMsRemaining = 0u;
    game->sessionEnded = 0u;
    game->demoActive = (unsigned)demo;
    CeimGS_PlayDestroy(game->play);
    game->play = NULL;
    CeimGS_DestroySession(game->session);
    game->session = NULL;
    if (!Rastan_FrontendPatchControlTarget(&game->frontend))
        return CEIMGS_GAME_FRONTEND_INVALID;
    game->frontend.dpC0 = demo ? 0x007Fu : 0xFFFFu;
    if (demo)
        game->frontend.playerMode = RAST_FRONTEND_ONE_PLAYER;
    Rastan_FrontendPrepareSession(&game->frontend);
    if (game->resources->stage.phase != 0u && !CeimGS_LoadPhase(game->resources, 0u))
        return CEIMGS_GAME_RESOURCE_FAILED;
    game->resources->stage = game->resources->initialStage;
    game->session = CeimGS_CreateSession(game->resources, clock, game->frontend.playerMode,
        Rastan_HighScoreFirstPlaceLo(&game->highScores),
        Rastan_HighScoreFirstPlaceHi(&game->highScores));
    if (game->session == NULL)
        return CEIMGS_GAME_SESSION_INIT_FAILED;
    game->play = CeimGS_PlayEnter(game->session);
    if (game->play == NULL)
        return CEIMGS_GAME_SESSION_INIT_FAILED;
    /* Cheats belong to one player session, never the next game or attract demo. */
    game->play->invulnerable = 0u;
    game->play->demoActive = (unsigned)demo;
    game->play->gameplayMode = CeimGS_GameplayModeForSession(game->gameplayEnhanced, (unsigned)demo);
    game->play->enhancedRulesUsed = (unsigned)(game->play->gameplayMode == CEIMGS_GAMEPLAY_ENHANCED);
    game->resources->resident02[0x9D2Bu] = (uint8_t)game->frontend.controlTarget;
    game->resources->resident02[0x9D2Cu] = (uint8_t)(game->frontend.controlTarget >> 8u);
    if (demo)
    {
        game->frontend.dpC0 = 0x007Fu;
        game->frontend.controlTarget = 0x9B95u;
        game->session->bank00[0xC0u] = 0x7Fu;
        game->session->bank00[0xC1u] = 0u;
        game->resources->resident02[0x9D2Bu] = 0x95u;
        game->resources->resident02[0x9D2Cu] = 0x9Bu;
    }
    if (!CeimGS_PlayFrame(game->play, 0u))
        return CEIMGS_GAME_SESSION_INIT_FAILED;
    memcpy(game->visibleE1, game->session->bankE1, sizeof(game->visibleE1));
    if (game->demoActive && game->play->demoEnded)
    {
        game->demoActive = 0u;
        game->sessionEnded = 1u;
        game->frontend.dpC0 = 0xFFFFu;
        if (!Rastan_FrontendPatchControlTarget(&game->frontend) || !CeimGS_AttractBegin(game))
            return CEIMGS_GAME_FRONTEND_INVALID;
        return CEIMGS_GAME_OK;
    }
    if (game->play->gameCompletePending)
    {
        if (!complete_game(game))
            return CEIMGS_GAME_FRONTEND_INVALID;
    }
    else if (game->play->gameOverPending)
    {
        if (!CeimGS_AttractGameOver(game))
            return CEIMGS_GAME_FRONTEND_INVALID;
        game->sessionEnded = 1u;
    }
    return CEIMGS_GAME_OK;
}

CeimGSGameStatus CeimGS_GamePrepareSession(CeimGSGame *g, const RastanRngReadTimeHex *clock)
{ return prepare_session(g, clock, 0); }
CeimGSGameStatus CeimGS_GameBeginDemo(CeimGSGame *g, const RastanRngReadTimeHex *clock)
{ return prepare_session(g, clock, 1); }

int CeimGS_GameBeginReady(CeimGSGame *game)
{
    if (game == NULL || game->play == NULL)
        return 0;
    RastanRespawnPresentation ready;
    if (!Rastan_BuildRespawnPresentation(game->session->newGame.phaseIndex, game->session->newGame.activePlayer, &ready))
        return 0;
    /* Original READY clears the stage while retaining score/status artwork. */
    memcpy(game->visibleE1, game->session->bankE1, sizeof(game->visibleE1));
    memset(game->visibleE1 + 0x2F00u, 0, 160u * 160u);
    memset(game->visibleE1 + 0x9D18u, 0, 160u);
    if (!ready_text(game, ready.playerReady, sizeof(ready.playerReady), ready.playerReadyX, ready.playerReadyY) ||
       !ready_text(game, ready.enteringRound, sizeof(ready.enteringRound), ready.enteringRoundX, ready.enteringRoundY))return 0;
    game->play->attackReleaseRequired = 1u;
    /* The initial Windows preparation draws one original frame before READY.
     * Do not charge that hidden update against the player's first stall
     * interval. Keep the retail threshold, tier and reference untouched. */
    if (!game->demoActive && game->session->newGame.phaseIndex == 0u &&
       game->play->engine.dpB4 == 1u && game->play->engine.dpBA == 0u)
        game->play->engine.dpB4 = 0u;
    game->readyMsRemaining=CEIMGS_READY_MS; /* Host UI only, same duration as respawn. */
    return 1;
}

void CeimGS_GameAdvanceReady(CeimGSGame *game, unsigned elapsedMs)
{
    if (game == NULL || game->paused || game->sessionEnded ||
       game->readyMsRemaining == 0u)return;
    if (elapsedMs >= game->readyMsRemaining)
    {
        game->readyMsRemaining = 0u;
        memcpy(game->visibleE1, game->session->bankE1, sizeof(game->visibleE1));
    }
    else
        game->readyMsRemaining -= elapsedMs;
}

CeimGSGameStatus CeimGS_GameFrame(CeimGSGame *game, uint32_t keys)
{
    return CeimGS_GameFrameElapsed(game, keys, CEIMGS_NOMINAL_FRAME_MS);
}

CeimGSGameStatus CeimGS_GameFrameElapsed(CeimGSGame *game, uint32_t keys, unsigned elapsedMs)
{
    if (game == NULL || game->play == NULL)
        return CEIMGS_GAME_INVALID_ARGUMENT;
    if (game->sessionEnded || game->paused)
        return CEIMGS_GAME_OK;
    if (game->readyMsRemaining != 0u)
        return CEIMGS_GAME_OK;
    if (!CeimGS_PlayFrameElapsed(game->play, keys, elapsedMs))
        return CEIMGS_GAME_SESSION_INIT_FAILED;
    memcpy(game->visibleE1, game->session->bankE1, sizeof(game->visibleE1));
    if (game->demoActive && game->play->demoEnded)
    {
        game->demoActive = 0u;
        game->sessionEnded = 1u;
        game->frontend.dpC0 = 0xFFFFu;
        if (!Rastan_FrontendPatchControlTarget(&game->frontend) || !CeimGS_AttractBegin(game))
            return CEIMGS_GAME_FRONTEND_INVALID;
        return CEIMGS_GAME_OK;
    }
    if (game->play->gameCompletePending)
    {
        if (!complete_game(game))
            return CEIMGS_GAME_FRONTEND_INVALID;
    }
    else if (game->play->gameOverPending)
    {
        if (!CeimGS_AttractGameOver(game))
            return CEIMGS_GAME_FRONTEND_INVALID;
        game->sessionEnded = 1u;
    }
    return CEIMGS_GAME_OK;
}

