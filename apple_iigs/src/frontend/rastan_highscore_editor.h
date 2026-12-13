/*
 CeimGS - High-score name editor interface

 Types and declarations for high-score name editor.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_HIGHSCORE_EDITOR_H
#define RASTAN_HIGHSCORE_EDITOR_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_highscore.h"

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_HIGHSCORE_EDITOR_TIMEOUT = 0x2A30,
    RASTAN_HIGHSCORE_EDITOR_TICK = 6,
    RASTAN_HIGHSCORE_EDITOR_CURSOR_VISIBLE_STYLE = 0xFFFF,
    RASTAN_HIGHSCORE_EDITOR_CURSOR_HIDDEN_STYLE = 0x0000
};

typedef enum RastanHighScoreEditorResult
{
    RASTAN_HIGHSCORE_EDITOR_RUNNING = 0,
    RASTAN_HIGHSCORE_EDITOR_COMMITTED = 1
} RastanHighScoreEditorResult;

typedef struct RastanHighScoreEditorState
{
    uint16_t rankedOffset;
    uint8_t rankIndex;
    uint8_t typedCount;
    uint16_t inactivityCounter;
    uint16_t cursorStyle;
    bool committed;
} RastanHighScoreEditorState;

/*
 * Pass57 / final RASTAN1 $02:12A6 entry state.  rankedOffset is the X value
 * returned by $1241 and must be one of $0000,$0010,$0020,$0030,$0040.
 */
bool Rastan_HighScoreEditorInit12A6(
    RastanHighScoreEditorState *state,
    uint16_t rankedOffset);

/*
 * Execute one released editor display/input iteration.  keyPending models the
 * post-$C018 keyboard-pending result.  The terminal +6 timeout commit occurs
 * before key handling exactly as in retail.
 */
RastanHighScoreEditorResult Rastan_HighScoreEditorStep(
    RastanHighScoreEditorState *state,
    RastanHighScoreBlock *block,
    bool keyPending,
    uint8_t key);

/* Explicit commit helper for typed owners that already know the editor exits. */
void Rastan_HighScoreEditorCommit(
    RastanHighScoreEditorState *state,
    RastanHighScoreBlock *block);

#ifdef __cplusplus
}
#endif

#endif
