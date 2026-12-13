/*
 CeimGS - Post-boss progression

 Reconstruct stage-completion actions following boss defeat.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_post_boss_runtime.h"

const uint8_t g_rastanPostBossSpawnCallCount[4] = {
    2, 2, 1, 1
};

RastanDcbIndex Rastan_PostBossDelaySpawn(void)
{
    RastanDcbIndex dcb =
        Rastan_DcbAlloc(RAST_DCB_POST_BOSS_PHASE_DELAY, 0, 0);
    RastanDcbView v = Rastan_DcbRead(dcb);

    /*
     * $03:4520:
     *   LDA #$0056
     *   JSR $3807
     *   LDA #$003C
     *   STA $2D19,X
     */
    v.step1 = RAST_POST_BOSS_DELAY_TICKS;
    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

RastanPostBossAdvance Rastan_PostBossDelayAdvance(
    RastanDcbView *delay,
    uint16_t *phaseIndex,
    int16_t *phaseAuxState)
{
    RastanPostBossAdvance result;

    /*
     * $03:452D:
     *   LDA STEP1
     *   DEC A
     *   STA STEP1
     *   BNE return
     *   INC $2A2D
     *   DEC $2A2F
     *
     * No free/type rewrite belongs to this local handler.
     */
    delay->step1 = (uint16_t)(delay->step1 - 1u);
    result.remainingTicks = delay->step1;
    result.expired = (delay->step1 == 0u);

    if (result.expired)
        Rastan_AdvanceTimedPhase(phaseIndex, phaseAuxState);

    return result;
}
