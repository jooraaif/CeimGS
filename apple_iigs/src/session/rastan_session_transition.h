/*
 CeimGS - Session transition definitions

 Native session transition values and shared state definitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SESSION_TRANSITION_H
#define RASTAN_SESSION_TRANSITION_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_audio_quiesce.h"
#include "rastan_continue_prompt.h"
#include "rastan_game_over_presenter.h"
#include "rastan_gameplay_hud_reset.h"
#include "rastan_highscore.h"
#include "rastan_highscore_editor.h"
#include "rastan_item_hud.h"
#include "rastan_phase_rebuild.h"

enum
{
    RASTAN_HIGHSCORE_EDITOR_PC    = 0x12A6,
    RASTAN_SESSION_TRANSITION_PC = 0x1905,
    RASTAN_RESPAWN_PC            = 0x19FE,
    RASTAN_SESSION_RESPAWN_COMMON_PC = 0x1A80,
    RASTAN_TERMINATE_HANDLER     = 0x9B95,
    RASTAN_JOYSTICK_HANDLER      = 0x9B7B,
    RASTAN_KEYBOARD_HANDLER      = 0x9B23
};

/* Historical Pass62 spelling: phase replacement already completed before $1A80. */
#define RASTAN_PHASE_RELOAD_PC RASTAN_SESSION_RESPAWN_COMMON_PC

typedef struct RastanSavedPlayerState
{
    uint16_t playerX;       /* $2A4B/$2A4D */
    uint16_t playerY;       /* $2A4F/$2A51 */
    uint16_t phaseIndex;    /* $2A53/$2A55 */
    int16_t reserveLives;   /* $2A57/$2A59 */
    uint16_t credits;       /* $2A5B/$2A5D */
    union { uint16_t extraLifeProgress; uint16_t raw64; }; /* $2A47/$2A49; raw64 compatibility */
    uint16_t scoreLow;      /* $2A3F/$2A43 */
    uint16_t scoreHigh;     /* $2A41/$2A45 */
} RastanSavedPlayerState;

typedef struct RastanSessionTransitionState
{
    uint16_t inputDeviceOffset; /* $2A25, 0/2 */
    uint16_t inputHandlerPatch; /* $9D2B */
    uint16_t raw9D39;
    uint16_t raw9D3B;
    uint16_t dp44;

    uint16_t phaseIndex;       /* $2A2D */
    uint16_t phaseAuxState;    /* $2A2F */
    int16_t reserveLives;      /* $2A37 */
    uint16_t credits;          /* $2A39 */
    uint16_t playerMode;       /* $2A3B */
    uint16_t activePlayer;     /* $2A3D */

    uint16_t playerX;          /* $2E81 */
    uint16_t playerY;          /* $2EF9 */
    union { uint16_t extraLifeProgress; uint16_t raw64; }; /* DP $64; raw64 compatibility */
    uint16_t scoreLow;         /* DP $5C */
    uint16_t scoreHigh;        /* DP $5E */

    RastanSavedPlayerState saved[2];
} RastanSessionTransitionState;


typedef struct RastanSessionAudioQuiesceBinding
{
    RastanAudioTransitionState *transitionState;
    RastanSfxState *sfxState;
    RastanAudioQuiescePlan *releasePlan;
    RastanAudioSfxStability stability;
    bool started;
    bool stabilityStarted;
} RastanSessionAudioQuiesceBinding;

void Rastan_SessionAudioQuiesceBindingInit(
    RastanSessionAudioQuiesceBinding *binding,
    RastanAudioTransitionState *transitionState,
    RastanSfxState *sfxState,
    RastanAudioQuiescePlan *releasePlan);

typedef struct RastanSessionContinuePromptBinding
{
    RastanContinuePromptState *promptState;
    uint16_t incomingC035;
    const RastanContinuePromptServices *services;
} RastanSessionContinuePromptBinding;

void Rastan_SessionContinuePromptBindingInit(
    RastanSessionContinuePromptBinding *binding,
    RastanContinuePromptState *promptState,
    uint16_t incomingC035,
    const RastanContinuePromptServices *services);

typedef struct RastanSessionGameOverBinding
{
    const RastanGameOverTypedBinding *presenter;
    uint16_t soundEffectsEnableWord;
    uint16_t *rawE0C035;
    uint16_t *rawE0C068;
} RastanSessionGameOverBinding;

void Rastan_SessionGameOverBindingInit(
    RastanSessionGameOverBinding *binding,
    const RastanGameOverTypedBinding *presenter,
    uint16_t soundEffectsEnableWord,
    uint16_t *rawE0C035,
    uint16_t *rawE0C068);

/*
 * Pass210 typed $1241 qualification/insertion owner.  `rankedOffset` is the
 * exact X-equivalent consumed by $12A6 when Carry is set: 0,$10,$20,$30,$40.
 */
typedef struct RastanSessionHighScoreQualificationBinding
{
    RastanHighScoreBlock *block;
    uint16_t rankedOffset;
    bool carrySet;
} RastanSessionHighScoreQualificationBinding;

void Rastan_SessionHighScoreQualificationBindingInit(
    RastanSessionHighScoreQualificationBinding *binding,
    RastanHighScoreBlock *block);

/*
 * Pass211 typed $12A6 execution binding.  Input is data, not a host execution
 * callback: callers publish at most one keyboard sample for the next released
 * editor iteration, and the session wrapper consumes that sample exactly once.
 */
typedef struct RastanSessionHighScoreEditorBinding
{
    RastanHighScoreBlock *block;
    RastanHighScoreEditorState state;
    bool active;
    bool keyPending;
    uint8_t key;
} RastanSessionHighScoreEditorBinding;

void Rastan_SessionHighScoreEditorBindingInit(
    RastanSessionHighScoreEditorBinding *binding,
    RastanHighScoreBlock *block);

void Rastan_SessionHighScoreEditorBindingSetInput(
    RastanSessionHighScoreEditorBinding *binding,
    bool keyPending,
    uint8_t key);

/*
 * Pass212 typed Pass66 owner for the changed-phase $19F0 JSR $099D call.
 * The live health/DP46 state and 24-bit memory/subservice ABI stay in the
 * already reconstructed Pass66 owner; Pass62 owns only when it is invoked.
 */
typedef struct RastanSessionGameplayHudBinding
{
    const RastanGameplayHudIo *io;
    RastanGameplayHudState *state;
} RastanSessionGameplayHudBinding;

void Rastan_SessionGameplayHudBindingInit(
    RastanSessionGameplayHudBinding *binding,
    const RastanGameplayHudIo *io,
    RastanGameplayHudState *state);

/*
 * Pass213 typed Pass184 owner for the changed-phase $19F6 JSR $1F1C call.
 * The caller supplies A=$FFFF, selecting the Pass70 resource-only path.
 */
typedef struct RastanSessionTransitionPhaseRebuildBinding
{
    RastanPhaseRebuildRuntimeState *state;
    const RastanPhaseRebuildServices *services;
    unsigned maxAttempts; /* host-safety cap; 0 preserves retail-unbounded retries */
    RastanPhaseRebuildExecution *executionOut;
    RastanPhaseRebuildExecStatus *statusOut;
} RastanSessionTransitionPhaseRebuildBinding;

void Rastan_SessionTransitionPhaseRebuildBindingInit(
    RastanSessionTransitionPhaseRebuildBinding *binding,
    RastanPhaseRebuildRuntimeState *state,
    const RastanPhaseRebuildServices *services,
    unsigned maxAttempts,
    RastanPhaseRebuildExecution *executionOut,
    RastanPhaseRebuildExecStatus *statusOut);

typedef struct RastanSessionTransitionHooks
{
    /* Pass207: typed Pass202 owner for the $1905 JSL $02:270C barrier. */
    RastanSessionAudioQuiesceBinding *audioQuiesce;
    /* Historical Pass65 host boundary; ABI/source history only after Pass207. */
    void (*raw270C)(void *user);

    /* Pass206: typed Pass64 owner for the $1926..$192F death/reset HUD clears. */
    const RastanItemHudIo *itemHudIo;
    /* Historical Pass64 host boundaries; ABI/source history only after Pass206. */
    void (*raw44FD)(void *user);
    void (*raw449C)(void *user);
    void (*raw44BB)(void *user);
    void (*raw44DE)(void *user);

    /* Pass208: typed Pass201 owner for the $193C JSR $0876 Carry contract. */
    RastanSessionContinuePromptBinding *continuePrompt0876;
    /* Historical Pass79 host boundary; ABI/source history only after Pass208. */
    bool (*continuePrompt)(void *user);

    /* Pass209: typed Pass205 owner for the sole $1954 JSR $073C call. */
    RastanSessionGameOverBinding *gameOver073C;
    /* Historical Pass78 host boundary; ABI/source history only after Pass209. */
    void (*gameOverPrep073C)(void *user);

    /* Pass210: typed Pass195/Pass56 owner for the sole $1957 JSR $1241 call. */
    RastanSessionHighScoreQualificationBinding *highscore1241;
    /* Historical Pass56 host boundary; ABI/source history only after Pass210. */
    bool (*highscoreQualify1241)(void *user);
    /* Pass211: resumable typed Pass200 owner for the sole $195C JSR $12A6. */
    RastanSessionHighScoreEditorBinding *highscoreEditor;
    /* Historical Pass57 host boundary; ABI/source history only after Pass211. */
    void (*highscoreEditor12A6)(void *user);

    /* Pass212: typed Pass66 owner for the changed-phase $19F0 JSR $099D. */
    RastanSessionGameplayHudBinding *gameplayHud099D;
    /* Historical Pass66 host boundary; ABI/source history only after Pass212. */
    void (*raw099D)(void *user);

    /* Pass213: typed Pass184 owner for changed-phase $19F6 JSR $1F1C(A=$FFFF). */
    RastanSessionTransitionPhaseRebuildBinding *phaseRebuild1F1C;
    /* Historical Pass70 host boundary; ABI/source history only after Pass213. */
    void (*raw1F1C)(uint16_t a, void *user);
    void *user;
} RastanSessionTransitionHooks;

typedef enum RastanSessionTransitionResult
{
    RASTAN_SESSION_TRANSITION_RETURN_FRONTEND = 0,
    RASTAN_SESSION_TRANSITION_RESPAWN_SAME_PHASE,
    RASTAN_SESSION_TRANSITION_RESPAWN_PHASE_CHANGED,
    RASTAN_SESSION_TRANSITION_INVALID_INPUT_DEVICE,
    RASTAN_SESSION_TRANSITION_AUDIO_PENDING,
    RASTAN_SESSION_TRANSITION_AUDIO_BINDING_MISSING,
    RASTAN_SESSION_TRANSITION_CONTINUE_BINDING_MISSING,
    RASTAN_SESSION_TRANSITION_GAME_OVER_BINDING_MISSING,
    RASTAN_SESSION_TRANSITION_GAME_OVER_OWNER_FAILED,
    RASTAN_SESSION_TRANSITION_HIGHSCORE_BINDING_MISSING,
    RASTAN_SESSION_TRANSITION_HIGHSCORE_EDITOR_BINDING_MISSING,
    RASTAN_SESSION_TRANSITION_HIGHSCORE_EDITOR_PENDING,
    RASTAN_SESSION_TRANSITION_GAMEPLAY_HUD_BINDING_MISSING,
    RASTAN_SESSION_TRANSITION_GAMEPLAY_HUD_OWNER_FAILED,
    RASTAN_SESSION_TRANSITION_PHASE_REBUILD_BINDING_MISSING,
    RASTAN_SESSION_TRANSITION_PHASE_REBUILD_OWNER_FAILED
} RastanSessionTransitionResult;

/* $196B..$19E9 after life/continue and exhausted-player score handling.
 * Saves/restores native player lanes only; the caller owns phase resources,
 * HUD and checkpoint reconstruction. No life is consumed by this owner. */
RastanSessionTransitionResult Rastan_SessionSelectAfterDeath(
    RastanSessionTransitionState *state);

/*
 * Shipping $02:1905..$19FD controller. It deliberately stops before the
 * checkpoint/area restoration program beginning at $19FE (next pass).
 */
RastanSessionTransitionResult Rastan_SessionTransition(
    RastanSessionTransitionState *state,
    const RastanSessionTransitionHooks *hooks);

uint16_t Rastan_SessionTransitionNextPc(
    RastanSessionTransitionResult result);

#endif

