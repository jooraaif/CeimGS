/*
 CeimGS - Frontend input waiting interface

 Types and declarations for frontend input waiting.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_INPUT_WAIT_H
#define RASTAN_INPUT_WAIT_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_INPUT_KEY_PENDING = 0x8000,
    RASTAN_INPUT_LATCH0_EVENT = 0x8000,
    RASTAN_INPUT_LATCH1_EVENT = 0x4000
};

typedef struct RastanInputLatchState
{
    uint16_t b0;          /* raw DP $B0 */
    uint16_t b2;          /* raw DP $B2 */
    uint16_t ac;          /* raw DP $AC edge latch */
    uint16_t ae;          /* raw DP $AE edge latch */
    uint16_t key2A9F;     /* final $02:2A9F */
    uint16_t joystick2A9D;/* final $02:2A9D */
} RastanInputLatchState;

typedef struct RastanInputSample
{
    uint16_t rawBfff;     /* 16-bit read at $E0:BFFF; high byte is $C000 keyboard */
    uint16_t rawC060;
    uint16_t rawC061;
} RastanInputSample;

typedef struct RastanInputPollResult
{
    bool carrySet;
    bool keyboardAccepted;
    bool c010Write;
    uint16_t c010Word;
    uint16_t keyWord;
    uint16_t joystickWord;
} RastanInputPollResult;

typedef void (*RastanRngStepFn)(void *user); /* closed Pass-49 $02:D107 */
typedef RastanInputSample (*RastanInputSampleFn)(void *user);
typedef int (*RastanC018SignFn)(void *user); /* nonzero => bit15/sign set */

typedef struct RastanInputWaitHooks
{
    RastanRngStepFn rngStepD107;
    RastanInputSampleFn sampleInput;
    RastanC018SignFn readC018Sign;
    void *user;
} RastanInputWaitHooks;

typedef struct RastanInputWaitResult
{
    bool carrySet;
    bool inputObserved;
    uint16_t remainingCounter;
    uint32_t pollCalls;
    uint32_t rngCalls;
    uint32_t c018Reads;
    RastanInputPollResult lastPoll;
} RastanInputWaitResult;

typedef enum RastanInputWaitStatus
{
    RASTAN_INPUT_WAIT_INVALID = -1,
    RASTAN_INPUT_WAIT_TIMEOUT = 0,
    RASTAN_INPUT_WAIT_EVENT = 1
} RastanInputWaitStatus;

/* Exact final RASTAN2 $03:0D93 two-channel raw edge-latch update. */
void Rastan_RawInputLatchStep(RastanInputLatchState *state,
                                   uint16_t rawC060,
                                   uint16_t rawC061);

/*
 * Body semantics of final $02:1EF7 after its leading Pass-49 RNG call.
 * Keyboard pending takes priority; otherwise executes $03:0D93 and the
 * $02:9B7E shared event-bit tail.
 */
RastanInputPollResult Rastan_DecodeInputPoll(
    RastanInputLatchState *state,
    RastanInputSample sample);

/* Full final $02:1EF7 including the leading $D107 RNG step. */
RastanInputPollResult Rastan_RunInputPoll(
    RastanInputLatchState *state,
    const RastanInputWaitHooks *hooks,
    uint32_t *rngCallCounter);

/*
 * Final $02:1EAB input-or-timeout scheduler.
 * maxC018Reads is a portable host-safety cap; shipping has no such cap.
 */
RastanInputWaitStatus Rastan_WaitInputOrTimeout(
    uint16_t timeoutCount,
    RastanInputLatchState *state,
    const RastanInputWaitHooks *hooks,
    uint32_t maxC018Reads,
    RastanInputWaitResult *result);

/*
 * Internal final $02:1EB0 entry: same scheduler body as $1EAB but without
 * the discarded priming $1EF7 poll.  Shipping pause/presentation code calls
 * this entry directly.
 */
RastanInputWaitStatus Rastan_WaitInputOrTimeoutBody(
    uint16_t timeoutCount,
    RastanInputLatchState *state,
    const RastanInputWaitHooks *hooks,
    uint32_t maxC018Reads,
    RastanInputWaitResult *result);

/* Final $02:1ED6 no-input sibling delay. Returns 1 on completion, 0 on invalid/safety cap. */
int Rastan_PacingDelay(uint16_t cycleCount,
                            const RastanInputWaitHooks *hooks,
                            uint32_t maxC018Reads,
                            RastanInputWaitResult *result);

#ifdef __cplusplus
}
#endif

#endif
