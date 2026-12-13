/*
 CeimGS - Attract and game-over presentation

 Production binding of the title, story, equipment and high-score sequences.
 See LEGAL.md for copyright and licensing information.
*/

/* Nonblocking production binding of $0512/$1070/$0BEC. The Windows wait
 * duration is user-requested; text, artwork, icon tables and rendering remain
 * owned by the released reconstruction. */
#include "game.h"
#include "rastan_title_attract.h"
#include "rastan_equipment_roll.h"
#include "rastan_chronicle_highscore.h"
#include "rastan_throne_blit.h"
#include "rastan_text_renderer.h"
#include "progression/rastan_scoreboard.h"
#include "rastan_frame_shapes.h"
#include "rastan_scroll_copy.h"
#include "rastan_game_over_presenter.h"
#include <stdio.h>
#include <string.h>

static uint8_t read8(uint32_t address, void *user)
{
    CeimGSGame *g = user;
    if ((address >> 16u) == 2u)
        return g->attract.bank02[address & 65535u];
    if ((address >> 16u) == 0xE0u)
        return g->resources->artE0[address & 65535u];
    return g->attract.screen[address & 65535u];
}

static void write8(uint32_t address, uint8_t value, void *user)
{
    CeimGSGame *g = user;
    if ((address >> 16u) == 2u)
        g->attract.bank02[address & 65535u] = value;
    else
        g->attract.screen[address & 65535u] = value;
}

static int text(CeimGSGame *g, const char *s, uint16_t x, uint16_t y, uint16_t style)
{
    RastanTextRendererIo io = {read8, write8, g};
    size_t i, n = strlen(s);
    if (n > 63u)
        return 0;
    g->attract.bank02[0xD194u] = (uint8_t)n;
    for (i = 0u; i < n; ++i)
        g->attract.bank02[0xD195u + i] = (uint8_t)(s[i] | 0x80u);
    const uint16_t start = x;
    if (!Rastan_TextRenderCounted(&io, 0xD194u, &x, y, style))
        return 0;
    /* The reserved name byte maps to a blank in the native font. Draw
     * only its new eight-pixel cell, never patch the original glyph table. */
    for (i = 0u; i < n; ++i)
        if ((uint8_t)(s[i] | 0x80u) == CEIMGS_HIGHSCORE_ENHANCED_MARK)
        {
            static const uint8_t diamond[7][4] =
            {
                {0x00, 0x0F, 0xF0, 0x00}, {0x00, 0xFF, 0xFF, 0x00},
                {0x0F, 0xF0, 0x0F, 0xF0}, {0xFF, 0x00, 0x00, 0xFF},
                {0x0F, 0xF0, 0x0F, 0xF0}, {0x00, 0xFF, 0xFF, 0x00},
                {0x00, 0x0F, 0xF0, 0x00}
            };
            const size_t cell = (size_t)start + 4u * i;
            if (cell + 4u > 160u || y + 7u >= 200u)
                return 0;
            for (unsigned row = 0u; row < 7u; ++row)
                memcpy(g->attract.screen + 0x2000u + (size_t)(y + row) * 160u + cell, diamond[row], 4u);
        }
    return 1;
}

static void clear(CeimGSGame *g)
{
    /* $297B/$296C clear the scene and its palette; keep the scoreboard. */
    memset(g->attract.screen + 0x2F00u, 0, 0x6E00u);
    memset(g->attract.screen + 0x9E20u, 0, 32u);
}

static int scroll_up(uint8_t *screen)
{
    RastanScrollCopyState state = {screen, 65536u};
    return Rastan_ScrollCopyExecute(&state, RASTAN_SCROLL_TARGET_UP, 1u) == RASTAN_SCROLL_COPY_OK;
}

static void publish(CeimGSGame *g)
{
    memcpy(g->visibleE1, g->attract.screen, sizeof(g->visibleE1));
}

static int throne(CeimGSGame *g, uint16_t x, uint16_t y)
{
    RastanThronePlan p;
    unsigned row;
    if (!Rastan_BuildThroneBlit(x, y, &p))
        return 0;
    for (row = 0u; row < p.rowCount; ++row)
        memcpy(g->attract.screen + (p.spans[row].destination & 65535u),
            g->resources->artE0 + (p.spans[row].source & 65535u), p.spans[row].bytes);
    return 1;
}

static int story(CeimGSGame *g)
{
    const RastanTitleAttractLine *lines;
    size_t i, n;
    RastanTitleAttractLine prompt = Rastan_TitleAttractPrompt();
    RastanScoreboardIo io = {read8, write8, g};
    clear(g);
    if (!Rastan_ScoreboardInitializeExecute(&io) || !throne(g, 6u, 88u))
        return 0;
    if (!text(g, prompt.text, prompt.x, prompt.y, RASTAN_STORY_STYLE))
        return 0;
    lines = Rastan_TitleAttractStoryLines(&n);
    for (i = 0u; i < n; ++i)
        if (!text(g, lines[i].text, lines[i].x, lines[i].y, RASTAN_STORY_STYLE))
            return 0;
    /* $0550 publishes exactly two palettes (64 bytes). */
    memcpy(g->attract.screen + 0x9E00u, g->resources->resident02 + 0x06A9u, 64u);
    publish(g);
    return 1;
}

static int scores(CeimGSGame *g)
{
    const RastanChronicleStaticLine *lines;
    RastanChronicleRow rows[5];
    size_t i, n;
    char s[64];
    clear(g);
    /* $073C cleanup / $1070 resumes the text scene in shadow palette bank one. */
    memset(g->attract.screen + 0x9D18u, 1u, 176u);
    lines = Rastan_ChronicleStaticLines(&n);
    for (i = 0u; i < n; ++i)
        if (!text(g, lines[i].text, lines[i].x, lines[i].y, lines[i].style))
            return 0;
    if (!Rastan_ChronicleBuildRows(&g->highScores, rows))
        return 0;
    for (i = 0u; i < 5u; ++i)
    {
        /* $1168: low-word score formatted as five digits plus literal 00. */
        (void)snprintf(s, sizeof(s), "%s%05u00 %s  %s", rows[i].ordinal,
            (unsigned)rows[i].storedScoreLow, rows[i].roundLabel, rows[i].name);
        if (!text(g, s, 0x1Eu, rows[i].y, 0xFFFFu))
            return 0;
    }
    memcpy(g->attract.screen + 0x9E20u, g->resources->resident02 + 0x06A9u, 32u);
    publish(g);
    return 1;
}

static int equipment_frame(CeimGSGame *g, int scrolling)
{
    RastanEquipmentIconFrame f;
    RastanDrawQueues queues;
    RastanRestoreStackState restore;
    RastanShapeExecMemory memory;
    RastanFrameShapesState renderer;
    unsigned i;
    if (!Rastan_EquipmentBuildIconFrame((uint16_t)g->attract.animation, &f))
        return 0;
    g->attract.animation = f.animationSelectorAfter;
    Rastan_DrawQueuesReset(&queues);
    Rastan_RestoreStackInit(&restore);
    if (scrolling)
        memset(g->attract.screen + 0x9310u, 0, 128u);
    memcpy(g->attract.drawPage, g->attract.screen, 65536u);
    memory.screen = g->attract.drawPage;
    memory.screenSize = 65536u;
    memory.stack = g->attract.stack;
    memory.stackSize = 65536u;
    memset(&renderer, 0, sizeof(renderer));
    renderer.queues = &queues;
    renderer.tables = &g->resources->shapeTables;
    renderer.code = &g->resources->shapeCode;
    renderer.restoreState = &restore;
    renderer.memory = &memory;
    for (i = 0u; i < 17u; ++i)
    {
        RastanDrawSubmitStatus r = Rastan_DrawSubmit(&queues,
            g->resources->shapeTables.groupBase, f.shapeToken[i], f.x[i], f.y[i],
            0u, (uint16_t)g->attract.scrollPixels, 0xFF60u, 0u, NULL);
        if (r != RAST_DRAW_QUEUED && r != RAST_DRAW_CLIPPED)
            return 0;
    }
    if (Rastan_FrameShapesDraw(&renderer, 0xFF60u) != RASTAN_FRAME_SHAPES_OK)
        return 0;
    if (scrolling && !scroll_up(g->attract.drawPage))
        return 0;
    publish(g);
    /* The original blit/scroll output owns only this viewport. Keep HUD and
     * margins out of the sprite layer, including partially clipped icons. */
    for (i = 0u; i < 160u; ++i)
        memcpy(g->visibleE1 + 0x2F10u + i * 160u,
        g->attract.drawPage + 0x2F10u + i * 160u, 128u);
    if (Rastan_FrameShapesRestore(&renderer, scrolling ? 0xFF60u: 0u) != RASTAN_FRAME_SHAPES_OK)
        return 0;
    return 1;
}

static int equipment_begin(CeimGSGame *g)
{
    const RastanEquipmentTextLine *lines = Rastan_EquipmentInitialLines();
    unsigned i;
    clear(g);
    g->attract.scrollPixels = 0u;
    g->attract.animation = 0u;
    for (i = 0u; i < 8u; ++i)
        if (!text(g, lines[i].text, lines[i].x, lines[i].y, 0xFFFFu))
            return 0;
    memcpy(g->attract.screen + 0x9E20u, g->resources->resident02 + 0x21CBu, 32u);
    memcpy(g->attract.screen + 0x9E00u, g->resources->resident02 + 0x06A9u, 32u);
    g->attract.screen[0x9E24u] = 0xF0u;
    g->attract.screen[0x9E25u] = 0x0Fu;
    memset(g->attract.screen + 0x9DB0u, 2u, 8u);
    return equipment_frame(g, 0);
}

static int menu_text(CeimGSGame *g, uint16_t pointer, uint16_t x, uint16_t y)
{
    RastanTextRendererIo io = {read8, write8, g};
    return Rastan_TextRenderCounted(&io, pointer, &x, y, 0xFFFFu);
}

static int throne_screen(CeimGSGame *g)
{
    RastanScoreboardIo io = {read8, write8, g};
    /* Released $03DC..$043D: rebuild the scoreboard/clean screen, then center
     * the ART throne at byte-X $38, row $38. This is not story $0512. */
    if (!Rastan_ScoreboardInitializeExecute(&io) || !throne(g, 0x38u, 0x38u))
        return 0;
    if (!menu_text(g, 0x0495u, 0x26u, 0x28u) ||
       !menu_text(g, 0x04ACu, 0x16u, 0xA8u) ||
       !menu_text(g, g->frontend.inputDeviceOffset == RAST_FRONTEND_INPUT_JOYSTICK ? 0x04DEu: 0x04E7u, 0x6Eu, 0xA8u) ||
       !menu_text(g, 0x04C3u, 0x26u, 0xB8u))
        return 0;
    memcpy(g->attract.screen + 0x9E00u, g->resources->resident02 + 0x06A9u, 64u);
    publish(g);
    return 1;
}

int CeimGS_AttractMenu(CeimGSGame *g)
{
    if (g == NULL || g->resources == NULL)
        return 0;
    g->attract.scene = RASTAN_ATTRACT_THRONE;
    g->attract.elapsedMs = 0u;
    return throne_screen(g);
}

int CeimGS_AttractBegin(CeimGSGame *g)
{
    if (g == NULL || g->resources == NULL)
        return 0;
    /* $059C restores the selected normal control vector after demo return. */
    if (!Rastan_FrontendPatchControlTarget(&g->frontend))
        return 0;
    g->resources->resident02[0x9D2Bu] = (uint8_t)g->frontend.controlTarget;
    g->resources->resident02[0x9D2Cu] = (uint8_t)(g->frontend.controlTarget >> 8u);
    memset(&g->attract, 0, sizeof(g->attract));
    memcpy(g->attract.bank02, g->resources->resident02, 65536u);
    /* Same high-score producer consumed by the production session HUD. */
    {
        uint16_t lo = Rastan_HighScoreFirstPlaceLo(&g->highScores);
        uint16_t hi = Rastan_HighScoreFirstPlaceHi(&g->highScores);
        g->attract.screen[0x60u] = (uint8_t)lo;
        g->attract.screen[0x61u] = (uint8_t)(lo >> 8u);
        g->attract.screen[0x62u] = (uint8_t)hi;
        g->attract.screen[0x63u] = (uint8_t)(hi >> 8u);
    }
    memcpy(g->visibleE1 + 0x2000u, g->titleShadow, 32768u);
    return 1;
}

int CeimGS_AttractCoin(CeimGSGame *g)
{
    g->attract.coinInserted = 1u;
    return CeimGS_AttractMenu(g);
}
/* $1954 -> $073C -> $1241/$12A6 -> return to frontend. Split the
 * presentation and input waits across Windows ticks, keeping the original
 * picture/text plans and qualification/editor owners. */
int CeimGS_AttractGameOver(CeimGSGame *g)
{
    RastanGameOverPlan plan;
    if (g == NULL || g->play == NULL || !CeimGS_AttractBegin(g))
        return 0;
    g->attract.finishedScore = g->play->score.score;
    g->attract.finishedEnhanced = g->play->enhancedRulesUsed;
    g->attract.finishedPhase = (uint8_t)g->session->newGame.phaseIndex;
    if (!Rastan_GameOverBuildPlan(g->session->newGame.activePlayer, 1u, &plan))
        return 0;
    memcpy(g->attract.screen + 0x2000u, g->resources->bonfire, 32768u);
    for (unsigned y = 0u; y < 200u; ++y)
        g->attract.screen[0x9D00u + y] &= 15u;
    memset(g->attract.screen + 0x9DB8u, 1u, 16u);
    if (!text(g, plan.player.text, plan.player.x, plan.player.y, 0xFFFFu) ||
       !text(g, plan.game.text, plan.game.x, plan.game.y, 0xFFFFu) ||
       !text(g, plan.over.text, plan.over.x, plan.over.y, 0xFFFFu))
        return 0;
    memcpy(g->attract.screen + 0x9E20u, g->attract.screen + 0x9E00u, 32u);
    g->attract.awaitGameOverAudio = 1u;
    g->attract.scene = RASTAN_ATTRACT_GAME_OVER;
    publish(g);
    return 1;
}

void CeimGS_AttractGameOverAudioDone(CeimGSGame *g, int soundCompleted)
{
    if (g->attract.scene != RASTAN_ATTRACT_GAME_OVER || !g->attract.awaitGameOverAudio)
        return;
    /* $073C: enabled SFX settles before 60 ticks; disabled output uses 300. */
    g->attract.awaitGameOverAudio = 0u;
    g->attract.elapsedMs = 0u;
    g->attract.gameOverWaitMs = soundCompleted ? 1000u: 5000u;
}

static int name_screen(CeimGSGame *g)
{
    char name[12];
    unsigned i, n = g->attract.editor.typedCount;
    unsigned off = RAST_HIGHSCORE_RECORDS_OFFSET + g->attract.editor.rankedOffset;
    if (!scores(g))
        return 0;
    for (i = 0u; i < n; ++i)
        name[i] = (char)(g->highScores.bytes[off + 6u + i] & 127u);
    for (i = n; i < 10u; ++i)
        name[i] = ' ';
    if (n < 10u && g->attract.editor.cursorStyle != 0u)
        name[n] = '_';
    name[10] = 0;
    if (g->attract.finishedEnhanced)
        name[n < 9u ? n: 9u] = (char)(CEIMGS_HIGHSCORE_ENHANCED_MARK & 0x7Fu);
    if (!text(g, g->attract.finishedEnhanced ? "9 CHARS - ENTER TO FINISH": "TYPE NAME - ENTER TO FINISH", 26u, 24u, 0xFFFFu) || !text(g, name, 106u, (uint16_t)(128u + g->attract.editor.rankIndex * 16u), 0xFFFFu))
        return 0;
    publish(g);
    return 1;
}

static int finish_game_over(CeimGSGame *g)
{
    if (g->play != NULL && g->play->gameOverPending && g->play->engine.playerMode != 0u)
    {
        int next = CeimGS_PlayNextTurn(g->play);
        if (next < 0)
            return 0;
        if (next > 0)
        {
            g->sessionEnded = 0u;
            memset(&g->attract, 0, sizeof(g->attract));
            memcpy(g->visibleE1, g->session->bankE1, sizeof(g->visibleE1));
            return 1;
        }
    }
    return CeimGS_AttractBegin(g);
}
/* Retail $02:1429 commits persistence before the controller selects a
 * surviving alternating player. A disk failure retains the in-memory table. */
static int highscore_editor_done(CeimGSGame *g)
{
    if (g->attract.finishedEnhanced)
        CeimGS_HighScoreMarkEnhanced(&g->highScores, g->attract.editor.rankIndex);
    (void)CeimGS_GameSaveHighScores(g);
    return finish_game_over(g);
}

int CeimGS_AttractKey(CeimGSGame *g, uint8_t key)
{
    if (g->attract.scene != RASTAN_ATTRACT_NAME_ENTRY)
        return 1;
    /* The marker is reserved, not a player-typed character. Enhanced
     * names have nine editable cells, leaving space for the suffix. */
    if ((key & 0x7Fu) == (CEIMGS_HIGHSCORE_ENHANCED_MARK & 0x7Fu) ||
       (g->attract.finishedEnhanced && g->attract.editor.typedCount >= 9u &&
        key != 0x8Du && key != 0x88u && key != 0xFFu))
    {
        g->attract.editor.inactivityCounter = 0u;
        g->attract.editorClock = 0u;
        return name_screen(g);
    }
    if (Rastan_HighScoreEditorStep(&g->attract.editor, &g->highScores, true, key) == RASTAN_HIGHSCORE_EDITOR_COMMITTED)
        return highscore_editor_done(g);
    g->attract.editorClock = 0u;
    return name_screen(g);
}

int CeimGS_AttractTick(CeimGSGame *g, unsigned ms)
{
    CeimGSAttract *a = &g->attract;
    int ok = 1;
    if (a->error)
        return 0;
    if (a->coinInserted)
        return 1;
    if (a->scene == RASTAN_ATTRACT_GAME_OVER && a->awaitGameOverAudio)
        return 1;
    a->elapsedMs += ms;
    switch (a->scene)
    {
    case RASTAN_ATTRACT_GAME_OVER:
        if (a->elapsedMs >= a->gameOverWaitMs)
        {
            /* One shared native ranking; the editor commit marks enhanced
             * provenance without changing score, rank or file structure. */
            int rank = Rastan_HighScoreInsert(&g->highScores, a->finishedPhase, a->finishedScore);
            if (rank < 0)
                ok = finish_game_over(g);
            else
            {
                ok = Rastan_HighScoreEditorInit12A6(&a->editor, (uint16_t)(rank * 16));
                a->scene = RASTAN_ATTRACT_NAME_ENTRY;
                a->elapsedMs = 0u;
                ok = ok && name_screen(g);
            }
        }
        break;
    case RASTAN_ATTRACT_NAME_ENTRY:
    {
        uint16_t previousStyle = a->editor.cursorStyle;
        /* Released $137D-$138A waits one C018 cycle per editor iteration.
         * Keep its +6 / $2A30 policy, independently of the 34ms game timer. */
        a->editorClock += ms * 60u;
        while (a->editorClock >= 1000u)
        {
            a->editorClock -= 1000u;
            if (Rastan_HighScoreEditorStep(&a->editor, &g->highScores, false, 0u) == RASTAN_HIGHSCORE_EDITOR_COMMITTED)
            {
                ok = highscore_editor_done(g);
                break;
            }
        }
        if (a->scene == RASTAN_ATTRACT_NAME_ENTRY && previousStyle != a->editor.cursorStyle)
            ok = name_screen(g);
        break;
    }
    case RASTAN_ATTRACT_TITLE:
        if (a->elapsedMs >= 5000u)
        {
            a->scene = RASTAN_ATTRACT_STORY;
            a->elapsedMs = 0u;
            ok = story(g);
        }
        break;
    case RASTAN_ATTRACT_STORY:
        if (a->elapsedMs >= 5000u)
        {
            a->scene = RASTAN_ATTRACT_SCORES;
            a->elapsedMs = 0u;
            ok = scores(g);
        }
        break;
    case RASTAN_ATTRACT_SCORES:
        if (a->elapsedMs >= 5000u)
        {
            a->scene = RASTAN_ATTRACT_EQUIPMENT;
            a->elapsedMs = 0u;
            ok = equipment_begin(g);
        }
        break;
    case RASTAN_ATTRACT_EQUIPMENT:
        if (a->elapsedMs >= 5000u && a->scrollPixels < 360u)
        {
            const RastanEquipmentTextLine *feed = Rastan_EquipmentFeedLines();
            ok = equipment_frame(g, 1);
            ok = ok && scroll_up(a->screen);
            ++a->scrollPixels;
            /* $0CBB INC $70 is inside the nine-frame loop (released bytes).
             * Feed the next text line only after those nine one-row scrolls. */
            if (a->scrollPixels % 9u == 0u && a->scrollPixels / 9u <= 39u)
            {
                const RastanEquipmentTextLine *l = &feed[a->scrollPixels / 9u - 1u];
                ok = ok && text(g, l->text, l->x, l->y, 0xFFFFu);
            }
        }
        else if (a->scrollPixels == 360u)
        {
            ok = CeimGS_AttractMenu(g);
        }
        break;
    case RASTAN_ATTRACT_DEMO: break; /* Platform starts the production session. */
    case RASTAN_ATTRACT_THRONE:
        /* User-requested Windows sequence: give this original selection page
         * the existing five-second frontend dwell before idle demo startup. */
        if (a->elapsedMs >= 5000u)
        {
            a->scene = RASTAN_ATTRACT_DEMO;
            a->elapsedMs = 0u;
        }
        break;
    }
    if (!ok)
        a->error = 1u;
    return ok;
}

