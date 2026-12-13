/*
 CeimGS - Respawn initialization interface

 Types and declarations for respawn initialization.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RESPAWN_BOOTSTRAP_H
#define RASTAN_RESPAWN_BOOTSTRAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "progression/rastan_checkpoints.h"
#include "progression/rastan_lives_round_hud.h"
#include "rastan_item_hud.h"

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_RESPAWN_SAME_PHASE_PC = 0x19FE,
    RASTAN_RESPAWN_COMMON_PC = 0x1A80,
    RASTAN_RESPAWN_RETURN_PC = 0x017D,
    RASTAN_RESPAWN_WAIT_COUNT = 0x00B4,
    RASTAN_RESPAWN_PALETTE_BYTES = 32,
    RASTAN_RESPAWN_PHASE_COUNT = 12
};

typedef enum RastanRespawnEntry
{
    RASTAN_RESPAWN_ENTRY_SAME_PHASE = 0,
    RASTAN_RESPAWN_ENTRY_PHASE_CHANGED = 1
} RastanRespawnEntry;

typedef enum RastanRespawnStatus
{
    RASTAN_RESPAWN_OK = 0,
    RASTAN_RESPAWN_INVALID_ARGUMENT,
    RASTAN_RESPAWN_INVALID_PHASE,
    RASTAN_RESPAWN_CHECKPOINT_NOT_FOUND,
    RASTAN_RESPAWN_SERVICE_MISSING,
    RASTAN_RESPAWN_SERVICE_FAILED
} RastanRespawnStatus;

typedef enum RastanRespawnService
{
    RASTAN_RESPAWN_SERVICE_NONE = 0,
    RASTAN_RESPAWN_SERVICE_STATUS_1549,
    RASTAN_RESPAWN_SERVICE_LIVES_ROUND_0AC0,
    RASTAN_RESPAWN_SERVICE_GAMEPLAY_HUD_099D,
    RASTAN_RESPAWN_SERVICE_READY_ROUND_PRESENT,
    RASTAN_RESPAWN_SERVICE_WAIT_1EAB,
    RASTAN_RESPAWN_SERVICE_DCB_PLAYER_8B5E,
    RASTAN_RESPAWN_SERVICE_SECTION_SPECIAL_41FD,
    RASTAN_RESPAWN_SERVICE_FIXED_ACTIVATION_26E6,
    RASTAN_RESPAWN_SERVICE_CLEAR_PALETTE_296C,
    RASTAN_RESPAWN_SERVICE_VIEWPORT_03C7,
    RASTAN_RESPAWN_SERVICE_PALETTE_COPY,
    RASTAN_RESPAWN_SERVICE_ITEM_HUD_CLEAR,
    RASTAN_RESPAWN_SERVICE_PHASE_AUDIO_030000,
    RASTAN_RESPAWN_SERVICE_PHASE_AUDIO_TAIL
} RastanRespawnService;

typedef struct RastanRespawnPresentation
{
    uint8_t playerReady[16];   /* Pascal length + 15 high-bit text bytes. */
    uint8_t enteringRound[18]; /* Pascal length + 17 high-bit text bytes. */
    uint16_t playerReadyX;
    uint16_t playerReadyY;
    uint16_t enteringRoundX;
    uint16_t enteringRoundY;
} RastanRespawnPresentation;

typedef struct RastanRespawnState
{
    uint16_t phaseIndex;       /* retail $2A2D */
    uint16_t activePlayer;     /* retail $2A3D: 0 or 1 */
    uint16_t reserveLives;     /* retail $2A37 */

    uint16_t playerX;          /* $2E81 */
    uint16_t playerY;          /* $2EF9 */
    uint16_t raw9D35;
    uint16_t raw9D37;
    uint16_t facing;           /* $2E09 */
    uint16_t viewX;            /* DP $6E */
    uint16_t viewY;            /* DP $70 */
    uint16_t weapon;           /* $2FE9 */
    uint16_t health;           /* $2BB1 */

    uint16_t c035;
    uint16_t c068;
    uint16_t shadow9E3E;
    uint16_t dp28;

    uint16_t dpB4;
    uint16_t dpB6;
    uint16_t dpB8;
    uint16_t dpBA;
    uint16_t dpBC;
    uint16_t dp66;
    uint16_t raw68;            /* retail DP $68: deliberately unnamed. */

    uint16_t rawA8;
    uint16_t raw45E3;
    uint16_t raw45E7;
    uint16_t raw45E9;
    uint16_t raw45EB;

    uint16_t checkpointIndex;
    uint16_t checkpointPalettePtr;

    uint16_t phaseAudioA;
    uint16_t phaseAudioX;
    uint16_t phaseAudioTailLo;
    uint16_t phaseAudioTailHi;

    uint16_t nextPc;
} RastanRespawnState;

typedef int (*RastanRespawnVoidService)(void *user);
typedef int (*RastanRespawnHudPlanService)(
    const RastanLivesRoundHudPlan *plan, void *user);
typedef int (*RastanRespawnPresentationService)(
    const RastanRespawnPresentation *presentation, void *user);
typedef int (*RastanRespawnWaitService)(uint16_t count, void *user);
typedef int (*RastanRespawnViewportService)(
    uint16_t viewX, uint16_t viewY, bool carrySet, void *user);
typedef int (*RastanRespawnPaletteService)(
    uint16_t sourceOffset, uint16_t byteCount, void *user);
typedef int (*RastanRespawnAudioInitService)(
    uint16_t a, uint16_t x, void *user);
typedef int (*RastanRespawnAudioTailService)(
    uint16_t lowWord, uint16_t highWord, void *user);

typedef struct RastanRespawnServices
{
    RastanRespawnVoidService status1549;
    RastanRespawnHudPlanService livesRound0AC0;
    RastanRespawnVoidService gameplayHud099D;
    RastanRespawnPresentationService presentReadyRound;
    RastanRespawnWaitService wait1EAB;

    RastanRespawnVoidService dcbPlayerBootstrap8B5E;
    RastanRespawnVoidService sectionSpecialInit41FD;
    RastanRespawnVoidService fixedActivation26E6;
    RastanRespawnVoidService clearCheckpointPalette296C;
    RastanRespawnViewportService buildInitialViewport03C7;
    RastanRespawnPaletteService installCheckpointPalette;

    const RastanItemHudIo *itemHudIo;

    RastanRespawnAudioInitService phaseAudioInit030000;
    RastanRespawnAudioTailService publishPhaseAudioTail;
    void *user;
} RastanRespawnServices;

typedef struct RastanRespawnExecution
{
    RastanRespawnStatus status;
    RastanRespawnService failedService;
    RastanRespawnPresentation presentation;
    RastanLivesRoundHudPlan livesRoundPlan;
    bool samePhasePresentationRan;
    bool viewportCarrySet;
} RastanRespawnExecution;

bool Rastan_BuildRespawnPresentation(
    uint16_t phaseIndex,
    uint16_t activePlayer,
    RastanRespawnPresentation *out);

RastanRespawnStatus Rastan_RespawnBootstrap(
    RastanRespawnEntry entry,
    RastanRespawnState *state,
    const RastanRespawnServices *services,
    RastanRespawnExecution *execution);

#ifdef __cplusplus
}
#endif

#endif
