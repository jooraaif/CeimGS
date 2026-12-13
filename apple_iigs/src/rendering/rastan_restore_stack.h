/*
 CeimGS - Background restoration stack interface

 Types and declarations for background restoration stack.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RESTORE_STACK_H
#define RASTAN_RESTORE_STACK_H

#include <stdint.h>

enum
{
    RAST_RESTORE_INIT_ADDR = 0x3297,
    RAST_RESTORE_ROPE_RENDERER_ADDR = 0x9A69,
    RAST_RESTORE_ROPE_ENTRY_ADDR = 0x9B4C,
    RAST_RESTORE_EXECUTOR_ADDR = 0xEC96,
    RAST_RESTORE_EXEC_CONT_ADDR = 0xECBD,
    RAST_RESTORE_ENTRY_ADDR = 0xECCD,
    RAST_RESTORE_SENTINEL_RAW_RETURN = 0xECE2,
    RAST_RESTORE_SENTINEL_LANDING = 0xECE3,
    RAST_RESTORE_SENTINEL_SP = 0xBEFC,
    RAST_RESTORE_ROPE_SCRATCH_SP_ADDR = 0xBD77,
    RAST_RESTORE_EXEC_SCRATCH_SP_ADDR = 0xFFE3
};

typedef struct RastanRestoreStackState
{
    /* Shipping RASTAN1 $02:3295. */
    uint16_t restoreSp;
    /* Host-visible saved caller SP. Retail scratch address is producer-specific:
     * $03:BD77 for rope renderer, $03:FFE3 for $EC96/$ECCD. */
    uint16_t scratchCpuSp;
} RastanRestoreStackState;

typedef struct RastanRestoreDrainPlan
{
    uint16_t callerCpuSp;
    uint16_t threadStartSp;
    uint16_t sentinelSp;
    uint16_t sentinelRawReturn;
    uint16_t sentinelLanding;
    uint8_t sentinelBank;
    uint16_t resetRestoreSp;
} RastanRestoreDrainPlan;

typedef void (*RastanRestoreThreadFn)(
    uint16_t threadStartSp,
    uint32_t sentinelLandingLong,
    void *user);

/* Shipping graphics init at $02:3297 initializes $3295 to $BEFC. */
void Rastan_RestoreStackInit(RastanRestoreStackState *state);

/* Shared producer contract used by both $03:9A69 rope renderer and $03:EC96. */
uint16_t Rastan_RestoreProducerBegin(
    RastanRestoreStackState *state,
    uint16_t callerCpuSp);

void Rastan_RestoreProducerEnd(
    RastanRestoreStackState *state,
    uint16_t producerCurrentSp);

/*
 * $03:EC96 pre-generated-code handoff: save caller S and switch S to $3295.
 * Return value is the stack pointer on which generated shape code executes.
 */
uint16_t Rastan_RestoreGeneratedBegin(
    RastanRestoreStackState *state,
    uint16_t callerCpuSp);

/*
 * $03:ECBD continuation: publish generated code's current S back to $3295.
 * Pass146 rastan_final_shape_executor.* now provides the portable backend for
 * the compiler-emitted pixel writes and generated undo records themselves.
 */
void Rastan_RestoreGeneratedEnd(
    RastanRestoreStackState *state,
    uint16_t generatedCurrentSp);

/*
 * Mechanical $03:ECCD RESTORE contract.  This callback façade remains useful
 * to callers that do not need to execute the generated undo code directly;
 * Pass146 provides the strict portable generated-thread executor.  Retail
 * constructs a bank-$03 sentinel whose RTL landing is $03:ECE3, then resets
 * $3295 to $BEFC after the chain reaches that sentinel.
 */
RastanRestoreDrainPlan Rastan_RestoreDrain(
    RastanRestoreStackState *state,
    uint16_t callerCpuSp,
    RastanRestoreThreadFn executeThread,
    void *user);

#endif
