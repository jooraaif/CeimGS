/*
 CeimGS - Session supervision interface

 Types and declarations for session supervision.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SESSION_SUPERVISOR_H
#define RASTAN_SESSION_SUPERVISOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rastan_poll_gate_state.h"
#include "rastan_player_pipeline.h"
#include "rastan_encounter_scheduler.h"
#include "rastan_health_status.h"
#include "rastan_audio_services.h"
#include "rastan_item_hud.h"
#include "rastan_pause.h"
#include "rastan_phase_rebuild.h"
#include "enemies/rastan_pest_wave.h"

/* Shipping RASTAN1 bank-$02 addresses owned by Pass 61. */
enum
{
    RASTAN_SESSION_PREP_PC       = 0x017D,
    RASTAN_SESSION_POLL_PC       = 0x0193,
    RASTAN_SESSION_FRAME_PC      = 0x02D8,
    RASTAN_SESSION_PIPELINE_PC   = 0x0332,
    RASTAN_SESSION_POST_PC       = 0x0361,
    RASTAN_SESSION_HIGHLEVEL_PC  = 0x1905
};

enum
{
    RASTAN_INPUT_JOYSTICK = 0,
    RASTAN_INPUT_KEYBOARD = 2
};

enum
{
    RASTAN_SESSION_SFX_DOC_FIRST_REG = 0xAE,
    RASTAN_SESSION_SFX_DOC_LAST_REG  = 0xBF,
    RASTAN_SESSION_SFX_DOC_STOP_VALUE = 0x01,
    RASTAN_SESSION_SFX_DOC_STOP_PASSES = 2,
    RASTAN_SESSION_SFX_SLOT_COUNT = 6,
    RASTAN_SESSION_MUSIC_CHANNEL_COUNT = 7
};

typedef struct RastanSessionState
{
    uint16_t phaseAuxState; /* $2A2F */
    union { uint16_t pollGateWord; uint16_t raw2A35; }; /* $2A35: Pass143 direct-access poll gate */
    uint16_t inputDeviceOffset; /* $2A25: 0 joystick, 2 keyboard */

    /* Late semantic bindings from Passes 50/51/65/114. */
    union { uint16_t musicFlag;    uint16_t raw2A21; }; /* $2A21: 0 disabled, $FFFF enabled */
    union { uint16_t sfxFlag;      uint16_t raw2A23; }; /* $2A23: 0 disables Pass-50/51 SFX */
    union { uint16_t soundVolume;  uint16_t raw2A27; }; /* $2A27: displayed SOUND VOLUME */
    uint16_t stereoCardWord; /* $E1:00CA: Pass-114 stereo-card relation word */
    union {
        uint16_t pauseDocSnapshotWord0; /* $2AA1: first word of Pass83 $2AA1..$2AC0 DOC snapshot */
        uint16_t raw2AA1;              /* compatibility alias */
    };

    uint16_t reserveLives; /* $2A37 */
    uint16_t credits;      /* $2A39 */
    union { uint16_t savedReserveLives0; uint16_t raw2A57; }; /* $2A57: Pass62 player-0 reserve mirror */
    union { uint16_t savedReserveLives1; uint16_t raw2A59; }; /* $2A59: Pass62 player-1 reserve mirror */
    union { uint16_t savedCredits0;      uint16_t raw2A5B; }; /* $2A5B: Pass62 player-0 credit mirror */
    union { uint16_t savedCredits1;      uint16_t raw2A5D; }; /* $2A5D: Pass62 player-1 credit mirror */
    uint16_t playerMode;   /* $2A3B */

    union { uint16_t frameCounter; uint16_t dp44; }; /* DP $44: Pass127 session-frame timebase */
    union {
        uint16_t sessionTransitionRequest; /* DP $48: Pass133 signed transition request */
        uint16_t dp48;                     /* compatibility alias */
    };

    union { uint16_t keyboardPaddleCache0; uint16_t raw9D39; }; /* Pass124 synthetic channel 0 */
    union { uint16_t keyboardPaddleCache1; uint16_t raw9D3B; }; /* Pass124 synthetic channel 1 */

    uint16_t dpB4; /* every-frame stall counter; tested every 16 */
    uint16_t dpB6; /* minimum horizontal progress before timer reset */
    uint16_t dpB8; /* pest-wave stall-delay threshold */
    uint16_t dpBA; /* pest-wave escalation / $5E speed-mask tier */
    uint16_t dpBC; /* horizontal-progress reference */
    uint16_t world2E81;

    uint16_t timer45E9; /* Necklace timer */
    uint16_t timer45EB; /* Rod timer */
    union { uint16_t rodPendingEnemyType;   uint16_t raw45ED; }; /* Pass125 pending killed-enemy DCB type */
    union { uint16_t rodBroadcastEnemyType; uint16_t raw45EF; }; /* Pass125 one-frame broadcast DCB type */
} RastanSessionState;

typedef enum RastanSessionKeyAction
{
    RASTAN_SESSION_KEY_CONTINUE_FRAME = 0,
    RASTAN_SESSION_KEY_PAUSED,
    RASTAN_SESSION_KEY_SFX_TOGGLED,
    RASTAN_SESSION_KEY_MUSIC_TOGGLED,
    RASTAN_SESSION_KEY_STEREO_TOGGLED,
    RASTAN_SESSION_KEY_SELECT_KEYBOARD,
    RASTAN_SESSION_KEY_SELECT_JOYSTICK,
    RASTAN_SESSION_KEY_FORCE_HIGHLEVEL
} RastanSessionKeyAction;

/* Compatibility spellings retained for pre-Pass-114 callers. */
#define RASTAN_SESSION_KEY_RAW23_TOGGLED RASTAN_SESSION_KEY_SFX_TOGGLED
#define RASTAN_SESSION_KEY_RAW21_TOGGLED RASTAN_SESSION_KEY_MUSIC_TOGGLED
#define RASTAN_SESSION_KEY_RAW83_TOGGLED RASTAN_SESSION_KEY_STEREO_TOGGLED
/* Pre-Pass83/183 DEBUG_CAPTURE spelling retained for source compatibility;
 * released Pass83/183 semantics are PAUSED. */
#define RASTAN_SESSION_KEY_DEBUG_CAPTURE RASTAN_SESSION_KEY_PAUSED

typedef struct RastanSessionPhaseRebuildBinding
{
    RastanPhaseRebuildRuntimeState *state;
    const RastanPhaseRebuildServices *services;
    unsigned maxAttempts; /* host-safety cap; 0 preserves retail-unbounded retries */
    RastanPhaseRebuildExecution *executionOut;
    RastanPhaseRebuildExecStatus *statusOut;
} RastanSessionPhaseRebuildBinding;

typedef struct RastanSessionPauseBinding
{
    RastanPauseState *state;
    const RastanPauseIo *io;
    RastanPauseResult *resultOut;
    RastanPauseStatus *statusOut;
} RastanSessionPauseBinding;

typedef struct RastanSessionPestWaveBinding
{
    uint16_t viewX;
    uint16_t viewY;
    RastanPestWaveScratch *scratch;
    RastanPestWaveResult *resultOut;
} RastanSessionPestWaveBinding;

/* Pass182 typed state/plan owner for the inline $93/$8D audio-control branches. */
enum
{
    RASTAN_SESSION_SFX_DISABLE_DOC_WRITE_COUNT =
        RASTAN_SESSION_SFX_DOC_STOP_PASSES *
        (RASTAN_SESSION_SFX_DOC_LAST_REG - RASTAN_SESSION_SFX_DOC_FIRST_REG + 1)
};

typedef struct RastanSessionSfxDisablePlan
{
    uint16_t accessControlWord; /* released $E1:00CA copied to $E0:C03C per pass */
    size_t docWriteCount;
    RastanDocWrite docWrites[RASTAN_SESSION_SFX_DISABLE_DOC_WRITE_COUNT];
} RastanSessionSfxDisablePlan;

typedef struct RastanSessionMusicReleasePlan
{
    size_t publicationCount;
    uint8_t channel[RASTAN_SESSION_MUSIC_CHANNEL_COUNT];
    uint16_t channelWord0[RASTAN_SESSION_MUSIC_CHANNEL_COUNT];
    uint16_t channelWord1[RASTAN_SESSION_MUSIC_CHANNEL_COUNT];
} RastanSessionMusicReleasePlan;

typedef struct RastanSessionAudioControlBinding
{
    RastanSfxState *sharedSfxState; /* Pass50/51 $03:0DC3 shared pool */
    uint16_t *channelWord0;             /* Pass65 $03:0EFF..$0F0B, 7 words */
    uint16_t *channelWord1;             /* Pass65 $03:0F0D..$0F19, 7 words */
    RastanSessionSfxDisablePlan *sfxDisablePlanOut;
    RastanSessionMusicReleasePlan *musicReleasePlanOut;
} RastanSessionAudioControlBinding;

/* MP17 opt-in host diagnostic; never changes retail routing or DP words.
 * A false pipelineInvoked means pipelineResult is not meaningful. */
typedef struct RastanSessionFrameReport
{
    bool pipelineInvoked;
    RastanPlayerPipelineResult pipelineResult;
    /* Read-only host diagnostic for the existing $3DE7 result. */
    bool encounterInvoked;
    RastanEncounterStepResult encounterResult;
} RastanSessionFrameReport;

typedef struct RastanSessionHooks
{
    /* Pass184: typed executable owner for Pass70 $02:1F1C. */
    const RastanSessionPhaseRebuildBinding *phaseRebuildBinding;
    /* Historical whole-$1F1C host boundaries; ABI/history only after Pass184. */
    void (*phaseRebuild)(uint16_t a, void *user);
    void (*raw1F1C)(uint16_t a, void *user);

    /* Pass179: typed executable binding for Pass110 $02:C26F. */
    const RastanSessionPestWaveBinding *pestWaveBinding;
    /* Historical Pass110 host boundaries; ABI/history only after Pass179. */
    void (*pestWave)(void *user);
    void (*rawC26F)(void *user);

    /* Pass180 typed Pass64 HUD service for Necklace/Rod expiry clears. */
    const RastanItemHudIo *itemHudIo;
    /* Historical Pass64 host boundaries; ABI/history only after Pass180. */
    void (*necklaceHudClear)(void *user);
    void (*raw44BB)(void *user);
    void (*rodHudClear)(void *user);
    void (*raw44DE)(void *user);

    /* Pass-155 typed executable owner for Pass-47 $0332..$035D. */
    RastanPlayerPipelineState *playerFrameState;
    const RastanPlayerPipelineServices *playerFrameServices;
    /* Pass175: retired whole-frame host boundary. Retained only for source/ABI
     * history; Rastan_SessionRunFrameAndRoute() never selects it. */
    void (*framePipeline)(void *user);

    /* Pass176: typed executable owner for Pass111 $02:3DE7. */
    RastanEncounterSchedulerState *encounterState;
    const RastanEncounterFrame *encounterFrame;
    const RastanEncounterSchedulerContext *encounterContext;
    RastanEncounterSpawn *encounterSpawnOut; /* optional publication sink */
    /* Historical Pass111 host boundaries; retained for source/ABI history only. */
    void (*encounterScheduler)(void *user);
    void (*raw3DE7)(void *user);

    /* Pass177: typed executable owner for Pass112 $02:359D. */
    RastanHealthStatusState *healthStatusState;
    RastanHealthStatusOutput *healthStatusOutput; /* optional publication sink */
    const RastanAudioServices *audioServices; /* Pass178 typed Pass50/51/149 backend */
    /* Historical Pass112 host boundaries; retained for source/ABI history only. */
    void (*postFrameStatus)(void *user);
    void (*raw359D)(void *user);

    /* Pass183: typed executable owner for Pass83 $01C9..$01FA PAUSED path. */
    const RastanSessionPauseBinding *pauseBinding;
    /* Historical whole-pause host boundary; ABI/history only after Pass183. */
    void (*debugCapture)(void *user);

    /* Pass182: typed state/plan binding for inline $93/$8D audio controls. */
    const RastanSessionAudioControlBinding *audioControlBinding;

    /* Historical inline Pass61 audio-control callbacks; ABI/history only after Pass182. */
    void (*sfxDisableFlush)(void *user);
    void (*raw23DisabledSideEffects)(void *user); /* compatibility fallback */
    void (*musicDisableRelease)(void *user);
    void (*raw21DisabledSideEffects)(void *user); /* compatibility fallback */
    void (*stereoRelationPublished)(uint16_t newStereoCardWord, void *user);
    void (*raw83Toggle)(uint16_t soundVolume, void *user); /* compatibility fallback */

    void *user;
} RastanSessionHooks;

/* $017D preparation. Returns $0193 after full success, $1905 on the Pass70 terminal tail, or $017D while a required typed rebuild cannot complete. */
uint16_t Rastan_SessionPrepare(
    RastanSessionState *state,
    const RastanSessionHooks *hooks);

/* $0193 increments DP $44 before the keyboard/frame gate. */
void Rastan_SessionBeginPoll(RastanSessionState *state);

/*
 * State-level model of $01A3..$02D5 after a key is present.
 * modifierBit1 is original bit 1 of $E0:C025 (Carry after two LSRs).
 */
RastanSessionKeyAction Rastan_SessionHandleKey(
    RastanSessionState *state,
    uint8_t key,
    bool modifierBit1,
    const RastanSessionHooks *hooks);

/* $02D8..$0331 pre-frame cadence/timers. */
void Rastan_SessionPreFrame(
    RastanSessionState *state,
    const RastanSessionHooks *hooks);

/*
 * $0332..$036E: invoke Pass-47 frame owner, then route by DP $48.
 * Returns $017D for another frame or $1905 for high-level controller.
 */
uint16_t Rastan_SessionRunFrameAndRoute(
    RastanSessionState *state,
    const RastanSessionHooks *hooks);

#endif
