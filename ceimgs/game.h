/*
 CeimGS - Production game interface

 Persistent game state and lifecycle, input and presentation interfaces.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_GAME_H
#define CEIMGS_GAME_H

#include <stddef.h>
#include <stdint.h>

#include "rastan_frontend_loop.h"
#include "rastan_highscore.h"
#include "resources.h"
#include "session.h"
#include "play.h"
#include "attract.h"
#include "highscore_storage.h"

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    CEIMGS_SHR_BANK_BYTES = 65536u,
    CEIMGS_TITLE_PAGE_BYTES = 32768u,
    CEIMGS_READY_MS = CEIMGS_RESPAWN_READY_MS
};

typedef enum CeimGSGameStatus
{
    CEIMGS_GAME_OK = 0,
    CEIMGS_GAME_INVALID_ARGUMENT,
    CEIMGS_GAME_TITLE_DECODE_FAILED,
    CEIMGS_GAME_FRONTEND_INVALID,
    CEIMGS_GAME_RESOURCE_FAILED,
    CEIMGS_GAME_SESSION_INIT_FAILED,
    CEIMGS_GAME_INPUT_UNAVAILABLE,
    /* Not a successful session: the real session/phase services are not yet connected. */
    CEIMGS_GAME_SESSION_NOT_CONNECTED
} CeimGSGameStatus;

/* Application lifetime owner: the frontend and high scores survive transitions
 * between attract mode, active play and the title screen. Session owns the
 * original memory/state; play owns the running gameplay composition.
 * visibleE1 is the completed frame exposed to the presentation layer. */
typedef struct CeimGSGame
{
    uint8_t visibleE1[CEIMGS_SHR_BANK_BYTES];
    uint8_t titleShadow[CEIMGS_TITLE_PAGE_BYTES];
    RastanFrontendState frontend;
    RastanHighScoreBlock highScores;
    CeimGSWriteHighScore writeHighScore;
    void *highScoreWriteUser;
    CeimGSHighScoreLoadResult highScoreLoadResult;
    unsigned highScoreWriteFailed;
    uint16_t c068;
    uint8_t initialized;
    unsigned paused;
    unsigned readyMsRemaining;
    unsigned sessionEnded, demoActive;
    /* Persistent player-game preference; active player play follows hot swaps. */
    unsigned gameplayEnhanced;
    CeimGSAttract attract;
    CeimGSResources *resources;
    CeimGSSession *session;
    CeimGSPlay *play;
} CeimGSGame;

/*
 * Production app initialization boundary M1.01:
 * use original RASTAN1 $06E9 TITLE presenter and $00AB frontend policy.
 * This is NOT a substitute for the still-unbound full $0000 bootstrap.
 * TITLE bytes must be supplied externally from the user's original media.
 */
CeimGSGameStatus CeimGS_GameStartTitle(
    CeimGSGame *game, const uint8_t *titlePacked, size_t titleBytes);

/* Supply actual Apple high-bit keycodes, not Windows VK codes. */
CeimGSGameStatus CeimGS_GameMenuKey(
    CeimGSGame *game, uint8_t appleHighBitKey);

CeimGSGameStatus CeimGS_GameStartOriginal(CeimGSGame *game,
    CeimGSReadResource read, void *user, CeimGSResourceError *error);
CeimGSGameStatus CeimGS_GamePrepareSession(CeimGSGame *game,
    const RastanRngReadTimeHex *clock);
CeimGSGameStatus CeimGS_GameBeginDemo(CeimGSGame *game, const RastanRngReadTimeHex *clock);
int CeimGS_GameBeginReady(CeimGSGame *game);
/* Advance only the initial host READY screen; no original game update. */
void CeimGS_GameAdvanceReady(CeimGSGame *game, unsigned elapsedMs);
CeimGSGameStatus CeimGS_GameFrame(CeimGSGame *game, uint32_t keys);
/* Elapsed time affects respawn READY only, never simulation step size. */
CeimGSGameStatus CeimGS_GameFrameElapsed(CeimGSGame *game, uint32_t keys, unsigned elapsedMs);
int CeimGS_GameQuitToTitle(CeimGSGame *game);
/* Optional host shortcut: only after the final boss has completed. */
int CeimGS_GameCanSkipEnding(const CeimGSGame *game);
int CeimGS_GameSkipEnding(CeimGSGame *game);
int CeimGS_GameQuitOverlay(CeimGSGame *game, uint8_t page[65536]);
int CeimGS_GameQuitChoicesOverlay(CeimGSGame *game, uint8_t page[65536]);
/* Windows-only overlays, drawn using original-style artwork. These IDs
 * select presentation rectangles, not original player actions or DCB types. */
typedef enum CeimGSHostPanel
{
    CEIMGS_PANEL_NONE = 0, CEIMGS_PANEL_QUIT, CEIMGS_PANEL_QUIT_CHOICES,
    CEIMGS_PANEL_SOUND, CEIMGS_PANEL_CAMERA, CEIMGS_PANEL_AUTOFIRE,
    CEIMGS_PANEL_HELP, CEIMGS_PANEL_KEYBOARD, CEIMGS_PANEL_JOYSTICK,
    CEIMGS_PANEL_TICKER, CEIMGS_PANEL_CHEATS, CEIMGS_PANEL_SCALE, CEIMGS_PANEL_PAUSE,
    CEIMGS_PANEL_PRESENTATION, CEIMGS_PANEL_GAMEPLAY
} CeimGSHostPanel;

int CeimGS_GameSoundOverlay(CeimGSGame *game, uint8_t page[65536], int enhanced, unsigned selected, unsigned music, unsigned sfx);
int CeimGS_GameCameraOverlay(CeimGSGame *game, uint8_t page[65536], int smooth);
/* Host panel colours are independent of the scene; PAUSED retains its ART mask. */
int CeimGS_GameAutoFireOverlay(CeimGSGame *game, uint8_t page[65536], int enabled);
/* Change mode at a host boundary between simulation updates. */
void CeimGS_GameSetGameplayEnhanced(CeimGSGame *game, unsigned enhanced);
int CeimGS_GameGameplayOverlay(CeimGSGame *game, uint8_t page[65536]);
int CeimGS_GamePresentationOverlay(CeimGSGame *game, uint8_t page[65536], int enhanced, int water);
int CeimGS_GameHelpOverlay(CeimGSGame *game, uint8_t page[65536]);
int CeimGS_GameKeyboardOverlay(CeimGSGame *game, uint8_t page[65536]);
int CeimGS_GameJoystickOverlay(CeimGSGame *game, uint8_t page[65536], int swap);
int CeimGS_GameTickerOverlay(CeimGSGame *game, uint8_t page[65536], int enabled);
int CeimGS_GameCheatsOverlay(CeimGSGame *game, uint8_t page[65536]);
int CeimGS_GameScaleOverlay(CeimGSGame *game, uint8_t page[65536], unsigned scale);
void CeimGS_GameHostPanelBgra(const CeimGSGame *game, const uint8_t page[65536], uint8_t bgra[320u * 200u * 4u], CeimGSHostPanel panel);
void CeimGS_GameShutdown(CeimGSGame *game);

/* Host file service is installed after resources load, before player input. */
void CeimGS_GameSetHighScoreWriter(CeimGSGame *game,
    CeimGSWriteHighScore write, void *user);
/* Called only on name-entry finalization, including inactivity timeout. */
int CeimGS_GameSaveHighScores(CeimGSGame *game);

const uint8_t *CeimGS_GameVisibleE1(const CeimGSGame *game);

#ifdef __cplusplus
}
#endif

#endif


