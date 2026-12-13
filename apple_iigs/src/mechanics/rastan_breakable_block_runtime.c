/*
 CeimGS - Breakable block runtime

 Reconstruct native block destruction and state transitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_breakable_block_runtime.h"

RastanBreakableHitResult Rastan_BreakableAcceptedHit(uint16_t oldStep)
{
    RastanBreakableHitResult r;

    r.newStep = (uint16_t)(oldStep + 2u);

    /* $3FC1 is reachable only from the live STEP1 == 0 branch. */
    r.entersDestruction = (uint8_t)(oldStep == 0u);
    r.requestClearBlockingState = (uint8_t)(oldStep == 0u);
    return r;
}

RastanBreakableDestructionStep Rastan_BreakableAdvanceDestruction(
    uint16_t oldStep)
{
    RastanBreakableDestructionStep r;

    r.newStep = (uint16_t)(oldStep + 2u);
    r.requestFreeDcb = (uint8_t)(
        r.newStep >= RAST_BREAKABLE_BLOCK_TERMINAL_STEP);
    return r;
}

bool Rastan_BreakableDestructionShapeOffset(
    uint16_t oldStep,
    uint16_t *offset)
{
    uint16_t value;

    switch (oldStep)
    {
    case 2u:
    case 4u:
        value = 1u;
        break;
    case 6u:
    case 8u:
        value = 2u;
        break;
    case 10u:
    case 12u:
        value = 3u;
        break;
    default:
        return false;
    }

    if (offset != 0)
        *offset = value;
    return true;
}
