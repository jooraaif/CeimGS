/*
 CeimGS - Fixed hazard callback execution interface

 Types and declarations for fixed hazard callback execution.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_FIXED_CALLBACK_EXECUTOR_H
#define RASTAN_FIXED_CALLBACK_EXECUTOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint16_t (*RastanFixedCallbackRead16Fn)(uint32_t address, void *user);
typedef void (*RastanFixedCallbackWrite16Fn)(uint32_t address, uint16_t value, void *user);
typedef uint16_t (*RastanFixedCallbackRngFn)(void *user);
typedef void (*RastanFixedCallbackDcbDispatchFn)(
    uint16_t dcbOffset,
    uint16_t dcbType,
    uint16_t drawQueueSelector,
    void *user);

typedef struct RastanFixedCallbackServices
{
    RastanFixedCallbackRead16Fn read16;
    RastanFixedCallbackWrite16Fn write16;
    void *memoryUser;
    RastanFixedCallbackRngFn rng;
    void *rngUser;

    /*
     * Mandatory semantic continuation for authored callbacks $4A13/$4A68,
     * which tail into resident DODCBS at $33F7.  Pass313 rejects either
     * callback before execution when this service is absent.
     */
    RastanFixedCallbackDcbDispatchFn dcbDispatch;
    void *dcbDispatchUser;
} RastanFixedCallbackServices;

typedef enum RastanFixedCallbackExecStatus
{
    RAST_FIXED_CALLBACK_EXEC_OK = 0,
    /* ABI/history value retained after Pass313; commercial execution never emits it. */
    RAST_FIXED_CALLBACK_EXEC_TAIL_DISPATCH = 1,
    RAST_FIXED_CALLBACK_EXEC_UNKNOWN_CALLBACK = 2,
    RAST_FIXED_CALLBACK_EXEC_MISSING_SERVICE = 3,
    RAST_FIXED_CALLBACK_EXEC_BAD_PROGRAM = 4,
    RAST_FIXED_CALLBACK_EXEC_STEP_LIMIT = 5
} RastanFixedCallbackExecStatus;

typedef struct RastanFixedCallbackExecResult
{
    RastanFixedCallbackExecStatus status;
    uint16_t callbackAddress;
    uint16_t finalA;
    uint16_t finalX;
    uint16_t finalY;
    uint32_t executedInstructions;
} RastanFixedCallbackExecResult;

/*
 * Execute one of the 118 binary-proven authored fixed callbacks through a
 * normalized resident-operation program. The program contains decoded
 * instruction facts, not a copy of the commercial RASTAN1 byte payload.
 *
 * Memory addresses supplied to read16/write16 are 24-bit Apple IIgs addresses:
 *   direct page -> bank $00
 *   resident absolute -> bank $02
 *   long operands -> their literal commercial bank
 *
 * Pass-49-compatible RNG remains the only mandatory external semantic service.
 * Resident allocator $3807 and forced-free $60BA are executed directly over
 * the same memory ABI so their population/high-water/DCB-lane effects remain
 * exact.  The two authored callbacks $4A13/$4A68 require dcbDispatch during
 * preflight; when bound, their commercial $33F7 tails execute the exact
 * resident DODCBS continuation ($33F7..$3413) over that same memory ABI and
 * publish active slots through the typed callback.  No raw host tail is
 * selected.
 */
RastanFixedCallbackExecResult Rastan_FixedCallbackExecute(
    uint16_t callbackAddress,
    const RastanFixedCallbackServices *services);

bool Rastan_FixedCallbackIsExecutable(uint16_t callbackAddress);
size_t Rastan_FixedCallbackExecutableCount(void);
uint16_t Rastan_FixedCallbackExecutableAt(size_t index);

#endif
