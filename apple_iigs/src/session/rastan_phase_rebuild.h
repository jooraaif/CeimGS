/*
 CeimGS - Phase reconstruction interface

 Types and declarations for phase reconstruction.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PHASE_REBUILD_H
#define RASTAN_PHASE_REBUILD_H

#include <stddef.h>
#include <stdint.h>

/* Shipping resident orchestrator $02:1F1C..$2124. */
typedef enum RastanPhaseRebuildResult
{
    RAST_PHASE_REBUILD_RETURN_FULL = 0,
    RAST_PHASE_REBUILD_RETURN_RESOURCE_ONLY,
    RAST_PHASE_REBUILD_TAIL_TO_SESSION_TRANSITION
} RastanPhaseRebuildResult;

typedef enum RastanPhaseRebuildEventKind
{
    RAST_PHASE_EVT_AUDIO_QUIESCE_270C,
    RAST_PHASE_EVT_STATUS_REFRESH_0AC0,
    RAST_PHASE_EVT_TRANSITION_PRESENT_230B,
    RAST_PHASE_EVT_TERMINAL_ZERO_RESERVE_CREDITS,
    RAST_PHASE_EVT_SCOREBOARD_INIT_1527,
    RAST_PHASE_EVT_TERMINAL_COPY_STATUS_06A9_9E00,
    RAST_PHASE_EVT_TAIL_SESSION_TRANSITION_1905,
    RAST_PHASE_EVT_CLEAR_DP44,
    RAST_PHASE_EVT_MASK_SHADOW_AND_VIDEO,
    RAST_PHASE_EVT_CLEAR_STAGE_SHADOW_298D,
    RAST_PHASE_EVT_BUILD_PLAYER_ROUND_TEXT,
    RAST_PHASE_EVT_RESOURCE_PREP_2474_RETRY,
    RAST_PHASE_EVT_MEMORY_LZW_DECODE_2B29,
    RAST_PHASE_EVT_DISK_PROTECTION_ACQUIRE_58A3_RETRY,
    RAST_PHASE_EVT_DISK_PROTECTION_VERDICT_5995,
    RAST_PHASE_EVT_COMPILE_RESIDENT_SHAPES_3297,
    RAST_PHASE_EVT_LOAD_STAGE_22CB_RETRY,
    RAST_PHASE_EVT_CLEAR_PHASE_AUX,
    RAST_PHASE_EVT_RESOURCE_ONLY_RETURN,
    RAST_PHASE_EVT_DCB_PLAYER_BOOTSTRAP_8B5E,
    RAST_PHASE_EVT_INSTALL_FIRST_CHECKPOINT,
    RAST_PHASE_EVT_GAMEPLAY_HUD_RESET_099D,
    RAST_PHASE_EVT_FIXED_ACTIVATION_INIT_26E6,
    RAST_PHASE_EVT_SECTION_SPECIAL_INIT_41FD,
    RAST_PHASE_EVT_CLEAR_CHECKPOINT_PALETTE_296C,
    RAST_PHASE_EVT_BUILD_INITIAL_VIEWPORT_03C7,
    RAST_PHASE_EVT_REDRAW_ACTIVE_ITEM_HUD,
    RAST_PHASE_EVT_INSTALL_CHECKPOINT_PALETTE,
    RAST_PHASE_EVT_PHASE_AUDIO_INIT_030000,
    RAST_PHASE_EVT_PUBLISH_PHASE_AUDIO_TAIL,
    RAST_PHASE_EVT_RETURN
} RastanPhaseRebuildEventKind;

/* Historical Pass70 names retained for source compatibility after later owners
 * proved stronger semantics in Pass73 ($1527), Pass92 ($2B29), and Pass94
 * ($58A3/$5995). Numeric event values are unchanged. */
#define RAST_PHASE_EVT_TERMINAL_PRESENT_1527 \
    RAST_PHASE_EVT_SCOREBOARD_INIT_1527
#define RAST_PHASE_EVT_TOOL_PREP_2B29 \
    RAST_PHASE_EVT_MEMORY_LZW_DECODE_2B29
#define RAST_PHASE_EVT_TOOL_LOAD_58A3_RETRY \
    RAST_PHASE_EVT_DISK_PROTECTION_ACQUIRE_58A3_RETRY
#define RAST_PHASE_EVT_TOOL_FINALIZE_5995 \
    RAST_PHASE_EVT_DISK_PROTECTION_VERDICT_5995

typedef struct RastanPhaseRebuildEvent
{
    RastanPhaseRebuildEventKind kind;
    uint16_t a;
    uint16_t x;
    uint16_t y;
} RastanPhaseRebuildEvent;

#define RAST_PHASE_REBUILD_MAX_EVENTS 32u

typedef struct RastanPhaseRebuildPlan
{
    RastanPhaseRebuildResult result;
    uint16_t phaseIndex;
    int16_t entryPhaseAuxState;
    int16_t exitPhaseAuxState;
    int16_t modeArg;
    uint16_t activePlayer;
    uint16_t loadedWidthBytes;
    uint16_t loadedHeightCells;
    uint16_t firstCheckpointIndex;
    RastanPhaseRebuildEvent events[RAST_PHASE_REBUILD_MAX_EVENTS];
    size_t eventCount;
} RastanPhaseRebuildPlan;

/*
 * Build the exact high-level scheduler contract after all retrying raw/tool
 * operations have eventually succeeded. `modeArg` is the word pushed at
 * $1F1C: negative => return immediately after stage load; nonnegative => run
 * the full DCB/player/viewport/audio rebuild. Shipping direct callers use
 * exactly 0 and $FFFF.
 */
typedef enum RastanPhaseServiceResult
{
    RAST_PHASE_SERVICE_OK = 0,
    RAST_PHASE_SERVICE_RETRY,
    RAST_PHASE_SERVICE_FAILED
} RastanPhaseServiceResult;

typedef enum RastanPhaseRebuildExecStatus
{
    RAST_PHASE_EXEC_OK = 0,
    RAST_PHASE_EXEC_INVALID_ARGUMENT,
    RAST_PHASE_EXEC_MISSING_SERVICE,
    RAST_PHASE_EXEC_SERVICE_FAILED,
    RAST_PHASE_EXEC_RETRY_LIMIT
} RastanPhaseRebuildExecStatus;

typedef struct RastanPhaseRebuildRuntimeState
{
    uint16_t phaseIndex;
    int16_t phaseAuxState;
    uint16_t activePlayer;
    uint16_t reserveLives;
    uint16_t credits;
    uint16_t dp44;
    uint16_t loadedWidthBytes;
    uint16_t loadedHeightCells;
    uint16_t firstCheckpointIndex;
} RastanPhaseRebuildRuntimeState;

typedef struct RastanPhaseRebuildServices
{
    int (*audioQuiesce270C)(void *user);
    int (*statusRefresh0AC0)(void *user);
    int (*transitionPresent230B)(void *user);
    union {
        int (*scoreboardInit1527)(void *user);
        int (*terminalPresent1527)(void *user); /* historical Pass70 misnomer */
    };
    int (*terminalCopyStatus)(uint16_t count, uint16_t source, uint16_t dest, void *user);
    int (*tailSessionTransition1905)(void *user);
    int (*maskShadowAndVideo)(void *user);
    int (*clearStageShadow298D)(void *user);
    int (*buildPlayerRoundText)(uint16_t phaseIndex, uint16_t activePlayer, void *user);
    RastanPhaseServiceResult (*resourcePrep2474)(uint16_t phaseIndex, uint16_t x,
                                                      uint16_t a, uint16_t *errorOut,
                                                      void *user);
    union {
        int (*memoryLzwDecode2B29)(void *user);
        int (*toolPrep2B29)(void *user); /* historical Pass70 misnomer */
    };
    RastanPhaseServiceResult (*protectionAcquire58A3)(void *user);
    int (*diskBPrompt2C07)(uint16_t error, void *user);
    union {
        int (*protectionVerdict5995)(void *user);
        int (*protectionFinalize5995)(void *user); /* historical Pass70 misnomer */
    };
    int (*compileResidentShapes3297)(void *user);
    RastanPhaseServiceResult (*loadStage22CB)(uint16_t phaseIndex,
                                                   uint16_t *widthBytesOut,
                                                   uint16_t *heightCellsOut,
                                                   uint16_t *errorOut,
                                                   void *user);
    int (*dcbPlayerBootstrap8B5E)(void *user);
    int (*installFirstCheckpoint)(uint16_t checkpointIndex, uint16_t activePlayer, void *user);
    int (*gameplayHudReset099D)(void *user);
    int (*fixedActivationInit26E6)(void *user);
    int (*sectionSpecialInit41FD)(void *user);
    int (*clearCheckpointPalette296C)(void *user);
    int (*buildInitialViewport03C7)(void *user);
    int (*redrawActiveItemHud)(void *user);
    int (*installCheckpointPalette)(uint16_t checkpointIndex, void *user);
    int (*phaseAudioInit030000)(uint16_t phaseIndex, void *user);
    int (*publishPhaseAudioTail)(uint16_t phaseIndex, void *user);
    void *user;
} RastanPhaseRebuildServices;

typedef struct RastanPhaseRebuildExecution
{
    RastanPhaseRebuildExecStatus status;
    RastanPhaseRebuildResult result;
    RastanPhaseRebuildEventKind failedEvent;
    unsigned resourceAttempts;
    unsigned protectionAttempts;
    unsigned stageAttempts;
    RastanPhaseRebuildPlan plan;
} RastanPhaseRebuildExecution;

int Rastan_BuildPhaseRebuildPlan(
    uint16_t phaseIndex,
    int16_t phaseAuxState,
    int16_t modeArg,
    uint16_t activePlayer,
    uint16_t loadedWidthBytes,
    uint16_t loadedHeightCells,
    RastanPhaseRebuildPlan *out);


RastanPhaseRebuildExecStatus Rastan_ExecutePhaseRebuild(
    RastanPhaseRebuildRuntimeState *state,
    int16_t modeArg,
    const RastanPhaseRebuildServices *services,
    unsigned maxAttempts,
    RastanPhaseRebuildExecution *out);

#endif
