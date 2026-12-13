/*
 CeimGS - Frontend input waiting

 Reconstruct native input waiting and transition decisions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_input_wait.h"

#include <string.h>

static int sign_set(uint16_t v)
{
    return (v & 0x8000u) != 0u;
}

static int hooks_valid(const RastanInputWaitHooks *hooks)
{
    return hooks != 0 && hooks->rngStepD107 != 0 &&
           hooks->sampleInput != 0 && hooks->readC018Sign != 0;
}

static void clear_result(RastanInputWaitResult *result)
{
    if (result != 0)
        memset(result, 0, sizeof(*result));
}

void Rastan_RawInputLatchStep(RastanInputLatchState *state,
                                   uint16_t rawC060,
                                   uint16_t rawC061)
{
    if (state == 0)
        return;

    if (sign_set(rawC060))
    {
        if (!sign_set(state->ac))
        {
            state->ac = (uint16_t)(state->ac - 1u);
            state->b0 = (uint16_t)(state->b0 - 1u);
        }
    }
    else
    {
        state->ac = 0u;
    }

    if (sign_set(rawC061))
    {
        if (!sign_set(state->ae))
        {
            state->ae = (uint16_t)(state->ae - 1u);
            state->b2 = (uint16_t)(state->b2 - 1u);
        }
    }
    else
    {
        state->ae = 0u;
    }
}

RastanInputPollResult Rastan_DecodeInputPoll(
    RastanInputLatchState *state,
    RastanInputSample sample)
{
    RastanInputPollResult r;
    uint16_t events = 0u;

    memset(&r, 0, sizeof(r));
    if (state == 0)
        return r;

    if ((sample.rawBfff & RASTAN_INPUT_KEY_PENDING) != 0u)
    {
        r.carrySet = true;
        r.keyboardAccepted = true;
        r.c010Write = true;
        r.c010Word = sample.rawBfff;
        r.keyWord = (uint16_t)((sample.rawBfff >> 8) & 0x00FFu);
        state->key2A9F = r.keyWord;
        return r;
    }

    Rastan_RawInputLatchStep(state, sample.rawC060, sample.rawC061);

    if (sign_set(state->b0))
    {
        events |= RASTAN_INPUT_LATCH0_EVENT;
        state->b0 = 0u;
    }
    if (sign_set(state->b2))
    {
        events |= RASTAN_INPUT_LATCH1_EVENT;
        state->b2 = 0u;
    }

    state->joystick2A9D = events;
    r.joystickWord = events;
    r.carrySet = events >= RASTAN_INPUT_LATCH1_EVENT;
    return r;
}

RastanInputPollResult Rastan_RunInputPoll(
    RastanInputLatchState *state,
    const RastanInputWaitHooks *hooks,
    uint32_t *rngCallCounter)
{
    RastanInputPollResult r;
    RastanInputSample sample;

    memset(&r, 0, sizeof(r));
    if (state == 0 || !hooks_valid(hooks))
        return r;

    hooks->rngStepD107(hooks->user);
    if (rngCallCounter != 0)
        ++*rngCallCounter;
    sample = hooks->sampleInput(hooks->user);
    return Rastan_DecodeInputPoll(state, sample);
}

static int paced_read(const RastanInputWaitHooks *hooks,
                      uint32_t maxC018Reads,
                      RastanInputWaitResult *result,
                      int *signOut)
{
    if (result->c018Reads >= maxC018Reads)
        return 0;

    hooks->rngStepD107(hooks->user);
    ++result->rngCalls;
    *signOut = hooks->readC018Sign(hooks->user) != 0;
    ++result->c018Reads;
    return 1;
}

static RastanInputWaitStatus wait_body(
    uint16_t timeoutCount,
    RastanInputLatchState *state,
    const RastanInputWaitHooks *hooks,
    uint32_t maxC018Reads,
    RastanInputWaitResult *result)
{
    uint16_t counter = timeoutCount;

    for (;;)
    {
        int c018Sign;

        result->lastPoll = Rastan_RunInputPoll(state, hooks, &result->rngCalls);
        ++result->pollCalls;
        if (result->lastPoll.carrySet)
        {
            result->carrySet = true;
            result->inputObserved = true;
            result->remainingCounter = 0u; /* shipping STZ $1ED4 */
            return RASTAN_INPUT_WAIT_EVENT;
        }

        if (!paced_read(hooks, maxC018Reads, result, &c018Sign))
        {
            result->remainingCounter = counter;
            return RASTAN_INPUT_WAIT_INVALID;
        }

        if (!c018Sign)
            continue; /* sign-clear phase repolls input */

        do {
            if (!paced_read(hooks, maxC018Reads, result, &c018Sign))
            {
                result->remainingCounter = counter;
                return RASTAN_INPUT_WAIT_INVALID;
            }
        } while (c018Sign);

        --counter;
        if (counter == 0u)
        {
            result->carrySet = false;
            result->inputObserved = false;
            result->remainingCounter = 0u;
            return RASTAN_INPUT_WAIT_TIMEOUT;
        }
    }
}

RastanInputWaitStatus Rastan_WaitInputOrTimeoutBody(
    uint16_t timeoutCount,
    RastanInputLatchState *state,
    const RastanInputWaitHooks *hooks,
    uint32_t maxC018Reads,
    RastanInputWaitResult *result)
{
    if (result == 0)
        return RASTAN_INPUT_WAIT_INVALID;
    clear_result(result);

    if (timeoutCount == 0u || state == 0 || !hooks_valid(hooks) || maxC018Reads == 0u)
    {
        result->remainingCounter = timeoutCount;
        return RASTAN_INPUT_WAIT_INVALID;
    }

    return wait_body(timeoutCount, state, hooks, maxC018Reads, result);
}

RastanInputWaitStatus Rastan_WaitInputOrTimeout(
    uint16_t timeoutCount,
    RastanInputLatchState *state,
    const RastanInputWaitHooks *hooks,
    uint32_t maxC018Reads,
    RastanInputWaitResult *result)
{
    if (result == 0)
        return RASTAN_INPUT_WAIT_INVALID;
    clear_result(result);

    if (timeoutCount == 0u || state == 0 || !hooks_valid(hooks) || maxC018Reads == 0u)
    {
        result->remainingCounter = timeoutCount;
        return RASTAN_INPUT_WAIT_INVALID;
    }

    /* $1EAB priming poll: side effects retained, Carry deliberately discarded. */
    result->lastPoll = Rastan_RunInputPoll(state, hooks, &result->rngCalls);
    ++result->pollCalls;

    return wait_body(timeoutCount, state, hooks, maxC018Reads, result);
}

int Rastan_PacingDelay(uint16_t cycleCount,
                            const RastanInputWaitHooks *hooks,
                            uint32_t maxC018Reads,
                            RastanInputWaitResult *result)
{
    uint16_t counter = cycleCount;

    if (result == 0)
        return 0;
    clear_result(result);

    if (cycleCount == 0u || !hooks_valid(hooks) || maxC018Reads == 0u)
    {
        result->remainingCounter = cycleCount;
        return 0;
    }

    while (counter != 0u)
    {
        int c018Sign;

        do {
            if (!paced_read(hooks, maxC018Reads, result, &c018Sign))
            {
                result->remainingCounter = counter;
                return 0;
            }
        } while (!c018Sign);

        do {
            if (!paced_read(hooks, maxC018Reads, result, &c018Sign))
            {
                result->remainingCounter = counter;
                return 0;
            }
        } while (c018Sign);

        --counter;
    }

    result->carrySet = false;
    result->remainingCounter = 0u;
    return 1;
}
