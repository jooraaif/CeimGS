/*
 CeimGS - Breakable block runtime interface

 Types and declarations for breakable block runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_BREAKABLE_BLOCK_RUNTIME_H
#define RASTAN_BREAKABLE_BLOCK_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>

#include "../dcb/rastan_dcb_runtime.h"

enum
{
    RAST_BREAKABLE_BLOCK_TYPE = 0x000A,
    RAST_BREAKABLE_BLOCK_HANDLER = 0x614F,
    RAST_BREAKABLE_BLOCK_TERMINAL_STEP = 0x000E
};

typedef struct RastanBreakableHitResult
{
    uint16_t newStep;
    uint8_t entersDestruction;
    uint8_t requestClearBlockingState;
} RastanBreakableHitResult;

typedef struct RastanBreakableDestructionStep
{
    uint16_t newStep;
    uint8_t requestFreeDcb;
} RastanBreakableDestructionStep;

/*
 * Shipping $03:614F only performs $3FC1 while STEP1 == 0.
 * A nonzero low-byte collision result executes two INC STEP1 instructions,
 * so the only live accepted hit is 0 -> 2 and immediately begins the
 * destruction phase / raw stage-state mutation path.
 */
RastanBreakableHitResult Rastan_BreakableAcceptedHit(uint16_t oldStep);

/* Post-break STEP += 2; shipping frees when the new STEP is >= $000E. */
RastanBreakableDestructionStep Rastan_BreakableAdvanceDestruction(
    uint16_t oldStep);

/*
 * Exact $625C,X destruction-shape table values reachable from shipping
 * STEP1 values 2,4,6,8,10,12: 1,1,2,2,3,3.
 */
bool Rastan_BreakableDestructionShapeOffset(
    uint16_t oldStep,
    uint16_t *offset);

#endif
