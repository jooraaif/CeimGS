/*
 CeimGS - Continue prompt interface

 Types and declarations for continue prompt.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CONTINUE_PROMPT_H
#define RASTAN_CONTINUE_PROMPT_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_CONTINUE_START_VALUE = 10,
    RASTAN_CONTINUE_CYCLES_PER_VALUE = 60,
    RASTAN_CONTINUE_CHECKED_CYCLES = 660,
    RASTAN_CONTINUE_TOTAL_INPUT_CALLS_TIMEOUT = 661,
    RASTAN_CONTINUE_THRONE_X = 0x0034,
    RASTAN_CONTINUE_THRONE_Y = 0x0040,
    RASTAN_CONTINUE_PALETTE_SOURCE = 0x06A9,
    RASTAN_CONTINUE_PALETTE_DEST = 0x9E00,
    RASTAN_CONTINUE_PALETTE_BYTES = 64,
    RASTAN_CONTINUE_CLEAR_START = 0x2F00,
    RASTAN_CONTINUE_CLEAR_END = 0x92FF
};

typedef struct RastanContinuePromptServices
{
    void (*partialPageClear298D)(void *user);
    void (*presentThrone0B0B)(uint16_t x, uint16_t y, void *user);
    void (*drawText)(uint16_t x, uint16_t y, const char *text, void *user);
    void (*publishShadowPalette)(uint16_t sourceOffset,
                                 uint16_t destinationOffset,
                                 uint16_t byteCount,
                                 void *user);
    void (*drawCountdown)(uint16_t value, uint16_t x, uint16_t y, void *user);
    void (*primeInput1EF7)(void *user);
    void (*paceC018)(void *user);
    int16_t (*currentInputX)(void *user);
    void *user;
} RastanContinuePromptServices;

typedef struct RastanContinuePromptState
{
    uint16_t savedC035;
    uint16_t c035;
    uint16_t textStyle;
    uint16_t countdown;
    uint16_t pacingCounter;
    uint8_t creditGlyph;
    uint32_t checkedCycles;
    uint32_t inputCalls;
    bool active;
} RastanContinuePromptState;

typedef enum RastanContinueStepResult
{
    RAST_CONTINUE_PENDING, RAST_CONTINUE_ACCEPTED, RAST_CONTINUE_TIMEOUT
} RastanContinueStepResult;
void Rastan_ContinueBegin(RastanContinuePromptState *state, uint16_t incomingC035,
    uint16_t credits, const RastanContinuePromptServices *services);
RastanContinueStepResult Rastan_ContinueStep(RastanContinuePromptState *state,
    const RastanContinuePromptServices *services);

/*
 * Pass79 / final RASTAN1 $02:0876.
 * Returns true for retail Carry set (negative-X input accepted) and false for
 * countdown timeout.  Missing typed backend callbacks are treated as no-op
 * presentation/pacing services; a missing currentInputX can never accept.
 */
bool Rastan_ContinuePrompt0876(
    RastanContinuePromptState *state,
    uint16_t incomingC035,
    uint16_t credits,
    const RastanContinuePromptServices *services);

#ifdef __cplusplus
}
#endif

#endif

