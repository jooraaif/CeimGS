/*
 CeimGS - High-score name editor

 Reconstruct native name-entry state and editing controls.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_highscore_editor.h"

#include <stddef.h>

static bool valid_ranked_offset(uint16_t rankedOffset)
{
    return rankedOffset <= 0x0040u &&
           (rankedOffset % RASTAN_HIGHSCORE_RECORD_BYTES) == 0u;
}

static size_t record_offset(const RastanHighScoreEditorState *state)
{
    return (size_t)RAST_HIGHSCORE_RECORDS_OFFSET +
           (size_t)state->rankedOffset;
}

bool Rastan_HighScoreEditorInit12A6(
    RastanHighScoreEditorState *state,
    uint16_t rankedOffset)
{
    if (state == 0 || !valid_ranked_offset(rankedOffset))
        return false;

    state->rankedOffset = rankedOffset;
    state->rankIndex = (uint8_t)(rankedOffset >> 4);
    state->typedCount = 0u;
    state->inactivityCounter = 0u;
    state->cursorStyle = RASTAN_HIGHSCORE_EDITOR_CURSOR_VISIBLE_STYLE;
    state->committed = false;
    return true;
}

void Rastan_HighScoreEditorCommit(
    RastanHighScoreEditorState *state,
    RastanHighScoreBlock *block)
{
    size_t r;

    if (state == 0 || block == 0 || state->committed ||
        !valid_ranked_offset(state->rankedOffset))
        return;

    r = record_offset(state);
    /* Original names are length-prefixed, not C strings. Backspacing
     * changes the logical count; trailing bytes need not be erased. */
    block->bytes[r + 5u] = state->typedCount;
    state->committed = true;
}

RastanHighScoreEditorResult Rastan_HighScoreEditorStep(
    RastanHighScoreEditorState *state,
    RastanHighScoreBlock *block,
    bool keyPending,
    uint8_t key)
{
    size_t r;

    if (state == 0 || block == 0 || !valid_ranked_offset(state->rankedOffset))
        return RASTAN_HIGHSCORE_EDITOR_COMMITTED;
    if (state->committed)
        return RASTAN_HIGHSCORE_EDITOR_COMMITTED;

    /* Cursor blink and automatic name completion share the inactivity
     * counter. Key input resets it even when the editor rejects a key. */
    state->cursorStyle =
        (state->inactivityCounter & 0x0080u) != 0u
            ? RASTAN_HIGHSCORE_EDITOR_CURSOR_HIDDEN_STYLE
            : RASTAN_HIGHSCORE_EDITOR_CURSOR_VISIBLE_STYLE;

    state->inactivityCounter =
        (uint16_t)(state->inactivityCounter + RASTAN_HIGHSCORE_EDITOR_TICK);
    if (state->inactivityCounter >= RASTAN_HIGHSCORE_EDITOR_TIMEOUT)
    {
        Rastan_HighScoreEditorCommit(state, block);
        return RASTAN_HIGHSCORE_EDITOR_COMMITTED;
    }

    if (!keyPending)
        return RASTAN_HIGHSCORE_EDITOR_RUNNING;

    /* Retail STZ $1489 happens for every detected key before key policy. */
    state->inactivityCounter = 0u;

    if (key == 0x8Du)
    {
        Rastan_HighScoreEditorCommit(state, block);
        return RASTAN_HIGHSCORE_EDITOR_COMMITTED;
    }

    if (key == 0x88u || key == 0xFFu)
    {
        if (state->typedCount != 0u)
            --state->typedCount;
        return RASTAN_HIGHSCORE_EDITOR_RUNNING;
    }

    if (state->typedCount >= RASTAN_HIGHSCORE_NAME_BYTES)
        return RASTAN_HIGHSCORE_EDITOR_RUNNING;

    if (key >= 0xE1u && key <= 0xFAu)
        key &= 0xDFu;

    r = record_offset(state);
    block->bytes[r + 6u + state->typedCount] = key;
    ++state->typedCount;
    return RASTAN_HIGHSCORE_EDITOR_RUNNING;
}
