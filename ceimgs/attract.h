/*
 CeimGS - Attract scene interface

 Scene state, name-entry state and nonblocking attract controls.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_ATTRACT_H
#define CEIMGS_ATTRACT_H

#include <stdint.h>
#include "rastan_highscore_editor.h"

typedef enum CeimGSAttractScene
{
    RASTAN_ATTRACT_TITLE, RASTAN_ATTRACT_STORY, RASTAN_ATTRACT_SCORES,
    RASTAN_ATTRACT_EQUIPMENT, RASTAN_ATTRACT_THRONE,
    RASTAN_ATTRACT_GAME_OVER, RASTAN_ATTRACT_NAME_ENTRY, RASTAN_ATTRACT_DEMO
} CeimGSAttractScene;

typedef struct CeimGSAttract
{
    uint8_t screen[65536], drawPage[65536], stack[65536], bank02[65536];
    CeimGSAttractScene scene;
    RastanHighScoreEditorState editor;
    uint32_t finishedScore;
    uint8_t finishedPhase;
    unsigned finishedEnhanced; /* Snapshot before the name editor opens. */
    unsigned awaitGameOverAudio, gameOverWaitMs, editorClock;
    unsigned elapsedMs, scrollPixels, animation, coinInserted, error;
} CeimGSAttract;

struct CeimGSGame;
int CeimGS_AttractBegin(struct CeimGSGame *game);
int CeimGS_AttractTick(struct CeimGSGame *game, unsigned elapsedMs);
void CeimGS_AttractGameOverAudioDone(struct CeimGSGame *game, int soundCompleted);
int CeimGS_AttractGameOver(struct CeimGSGame *game);
int CeimGS_AttractKey(struct CeimGSGame *game, uint8_t key);
int CeimGS_AttractMenu(struct CeimGSGame *game);
int CeimGS_AttractCoin(struct CeimGSGame *game);
#endif

