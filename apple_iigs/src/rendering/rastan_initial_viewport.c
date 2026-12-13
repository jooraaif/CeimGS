/*
 CeimGS - Initial viewport rendering

 Reconstruct the initial stage viewport and its display preparation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_initial_viewport.h"

static const uint16_t kPhaseAuxTable[RASTAN_PHASE_COUNT] = {
    0x0020u, 0x0044u, 0xFFFFu,
    0x0072u, 0x0090u, 0xFFFFu,
    0x00C8u, 0x00EAu, 0xFFFFu,
    0x0132u, 0x0144u, 0xFFFFu
};

void Rastan_ClearCheckpointPalette(
    RastanViewportWrite8Fn write8,
    void *user)
{
    uint32_t address;

    if (write8 == 0)
    {
        return;
    }

    for (address = RASTAN_CHECKPOINT_PALETTE_SHADOW;
         address < RASTAN_CHECKPOINT_PALETTE_SHADOW +
                   RASTAN_CHECKPOINT_PALETTE_BYTES;
         ++address) {
        write8(address, 0u, user);
    }
}

bool Rastan_PhasePrepCarry(uint16_t phase)
{
    if (phase >= RASTAN_PHASE_COUNT)
    {
        return false;
    }

    /*
     * Shipping $02:26E6:
     *   phase*2 uses ASL with all valid phases below $8000, so C=0.
     *   negative table entry -> branch directly to STZ/RTS, preserving C=0.
     *   nonnegative entry -> copy loop exits through CPX #0, which sets C=1.
     */
    return (kPhaseAuxTable[phase] & 0x8000u) == 0u;
}

RastanInitialViewportCall Rastan_BuildInitialViewportCall(
    uint16_t viewX,
    uint16_t viewY,
    bool carryIn)
{
    RastanInitialViewportCall call;

    call.stride = RASTAN_VIEWPORT_STRIDE;
    call.x = (uint16_t)(viewX + RASTAN_VIEWPORT_X_BIAS +
                        (carryIn ? 1u : 0u));
    call.y = viewY;
    call.stackAddress = RASTAN_VIEWPORT_STACK_ADDRESS;
    call.updateHEntry24 = RASTAN_UPDATEH_ENTRY24;
    call.carryIn = carryIn;

    return call;
}

RastanInitialViewportCall Rastan_BuildRespawnViewportCall(
    uint16_t phase,
    uint16_t viewX,
    uint16_t viewY)
{
    return Rastan_BuildInitialViewportCall(
        viewX, viewY, Rastan_PhasePrepCarry(phase));
}
