/*
 CeimGS - Lives and round display

 Reconstruct native lives and round-number HUD presentation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_lives_round_hud.h"

#include "rastan_progression.h"

bool Rastan_BuildLivesRoundHudPlan(
    uint16_t reserveLives,
    uint16_t phase,
    RastanLivesRoundHudPlan *plan)
{
    uint16_t round;
    if (!plan || phase >= 12u)
        return false;

    round = Rastan_GetRoundForPhase(phase);

    /* $0AC0 temporarily patches the low 16 bits of JSL $03:C10A at $CFBB. */
    plan->trampolineOperandAddress = 0xCFBCu;
    plan->temporaryRendererTarget = 0xBD85u;
    plan->restoreRendererTarget = 0xC10Au;

    plan->reserveLives.value = reserveLives;
    plan->reserveLives.x = 0x0089u;
    plan->reserveLives.y = 0x00BAu;
    plan->reserveLives.formatterAddress = 0xD07Du;
    plan->reserveLives.rendererAddress = 0xCFC0u;
    plan->reserveLives.rendererY = 0x0001u;

    plan->round.value = round;
    plan->round.x = 0x0089u;
    plan->round.y = 0x00C0u;
    plan->round.formatterAddress = 0xD07Du;
    plan->round.rendererAddress = 0xCFC0u;
    plan->round.rendererY = 0x0001u;

    return true;
}
