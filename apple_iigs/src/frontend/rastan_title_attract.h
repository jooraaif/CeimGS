/*
 CeimGS - Title and attract presentation interface

 Types and declarations for title and attract presentation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_TITLE_ATTRACT_H
#define RASTAN_TITLE_ATTRACT_H

#include "rastan_frontend_loop.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_TITLE_PRESENTER_06E9 = 0x06E9,
    RASTAN_STORY_ATTRACT_0512 = 0x0512,
    RASTAN_REPEAT_GATE_04F0 = 0x04F0,
    RASTAN_COMMON_EXIT_0506 = 0x0506,
    RASTAN_SCOREBOARD_1527 = 0x1527,
    RASTAN_THRONE_WINDOW_0B0B = 0x0B0B,
    RASTAN_TEXT_RENDERER_CFBB = 0xCFBB,
    RASTAN_WAIT_1EAB = 0x1EAB,
    RASTAN_CHRONICLE_HIGHSCORE_1070 = 0x1070,
    RASTAN_EQUIPMENT_ROLL_0BEC = 0x0BEC,
    RASTAN_ATTRACT_INPUT_HANDLER_9B95 = 0x9B95,
    RASTAN_ATTRACT_SESSION_00E3 = 0x00E3,
    RASTAN_FRONTEND_MENU_PC = 0x00C9,
    RASTAN_PRESENTATION_DELAY = 0x012C,
    RASTAN_ATTRACT_DP_C0 = 0x007F,
    RASTAN_NORMAL_DP_C0 = 0xFFFF,
    RASTAN_STORY_STYLE = 0xFFFF,
    RASTAN_SHADOW_PALETTE_BYTES = 64
};

typedef struct RastanTitleAttractLine
{
    uint16_t pointer;
    uint16_t x;
    uint16_t y;
    const char *text;
} RastanTitleAttractLine;

typedef enum RastanTitleAttractResult
{
    RASTAN_TITLE_ATTRACT_INVALID = 0,
    RASTAN_TITLE_ATTRACT_EXIT_TO_MENU = 1,
    RASTAN_TITLE_ATTRACT_REPEAT_GATE = 2,
    RASTAN_TITLE_ATTRACT_REENTER_0512 = 3
} RastanTitleAttractResult;

typedef void (*RastanTitleAttractVoidFn)(void *user);
typedef void (*RastanTitleAttractWindowFn)(uint16_t x, uint16_t y, void *user);
typedef void (*RastanTitleAttractTextFn)(uint16_t pointer,
                                              uint16_t x,
                                              uint16_t y,
                                              uint16_t style,
                                              void *user);
typedef void (*RastanTitleAttractBlockFn)(uint32_t source,
                                               uint32_t destination,
                                               uint16_t byteCount,
                                               void *user);
typedef int (*RastanTitleAttractWaitFn)(uint16_t ticks, void *user);
typedef int (*RastanTitleAttractCarryFn)(void *user);
typedef void (*RastanTitleAttractSessionFn)(RastanFrontendState *state,
                                                 int16_t *dp48,
                                                 void *user);

typedef struct RastanTitleAttractHooks
{
    RastanTitleAttractVoidFn scoreboard1527;
    RastanTitleAttractWindowFn throneWindow0B0B;
    RastanTitleAttractTextFn textCFBB;
    RastanTitleAttractBlockFn publishShadowPalette;
    RastanTitleAttractWaitFn wait1EAB;
    RastanTitleAttractVoidFn chronicleHighScore1070;
    RastanTitleAttractCarryFn equipmentRoll0BEC;
    RastanTitleAttractSessionFn runSession00E3;
    RastanTitleAttractBlockFn clearShadowPalette;
    RastanTitleAttractVoidFn titlePresenter06E9;
    void *user;
} RastanTitleAttractHooks;

const RastanTitleAttractLine *Rastan_TitleAttractStoryLines(size_t *count);
RastanTitleAttractLine Rastan_TitleAttractPrompt(void);

/*
 * Execute one released $02:0512 story/chronicle/equipment/attract pass.
 * wait1EAB/equipmentRoll0BEC return nonzero for Carry set (input/abort).
 * A negative DP $48 after $00E3 is the released user-interrupt exit test.
 */
RastanTitleAttractResult Rastan_TitleAttractRun0512(
    RastanFrontendState *state,
    int16_t *dp48,
    const RastanTitleAttractHooks *hooks);

/*
 * Execute the released $02:04F0 gate reached after an uninterrupted attract
 * session: title presenter, 300-count wait, then either common exit or re-entry
 * at $0512.
 */
RastanTitleAttractResult Rastan_TitleAttractRunRepeatGate04F0(
    RastanFrontendState *state,
    const RastanTitleAttractHooks *hooks);

#ifdef __cplusplus
}
#endif

#endif
