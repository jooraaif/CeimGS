/*
 CeimGS - Terrain classification

 Reconstruct the native classification of terrain and movement constraints.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_terrain_classifier.h"

static RastanGroundClassResult make_result(uint16_t a, uint16_t y)
{
    RastanGroundClassResult r;
    r.a = a;
    r.y = y;
    return r;
}

uint16_t Rastan_GroundSelectorFromXtra1(uint16_t xtra1)
{
    return (uint16_t)(xtra1 ^ 0x8000u);
}

RastanGroundClassResult Rastan_ClassifyGroundA2C9(
    uint16_t selectorWord,
    const RastanTerrainProbeSetup *setup,
    const RastanTerrainProbeOps *ops)
{
    RastanTerrain368CResult initial;
    const bool selectorNegative = ((int16_t)selectorWord < 0);

    if (setup == 0 || ops == 0 || ops->surface368C == 0)
        return make_result(RAST_GROUND_REVERSE, 0);

    /*
     * $A2C9:
     *   STA $A3A5
     *   JSR $368C
     */
    initial = ops->surface368C(setup, 0, 0, ops->user);

    if (initial.carrySet)
    {
        RastanTerrainClearanceFn clearance =
            selectorNegative ? ops->clearance36F9 : ops->clearance3750;

        if (clearance == 0)
            return make_result(RAST_GROUND_REVERSE, 0);

        /*
         * Immediate clearance:
         *
         * negative selector:
         *   LDX #$FFFC / JSR $36F9
         *
         * nonnegative selector:
         *   LDX #$0002 / JSR $3750
         *
         * Any nonzero A returns class 1.
         */
        if (clearance(setup, 0, ops->user) != 0u)
            return make_result(RAST_GROUND_ADVANCE, 0);

        /*
         * Blocked at current height: $A2C9 tries exactly two levels above,
         * each 32 pixels apart.
         *
         * X loop starts at 3 and decrements before each attempt; returned Y is:
         *
         *   first successful level  -> 1
         *   second successful level -> 2
         */
        for (uint16_t level = 1; level <= 2; ++level)
        {
            int16_t yShift = (int16_t)(-32 * (int16_t)level);

            /* Retail $A2FA/$A326 SEC/SBC20/BCC returns class0 on
             * unsigned underflow; it never probes a wrapped negative row. */
            if ((uint16_t)setup->anchorY < 32u * level)
                return make_result(RAST_GROUND_REVERSE, 0);
            if (clearance(setup, yShift, ops->user) != 0u)
                return make_result(RAST_GROUND_STEP_UP, level);
        }

        return make_result(RAST_GROUND_REVERSE, 0);
    }

    /*
     * Carry clear enters $A343.
     *
     * The helper temporarily shifts dp $4A by one 16-pixel cell. The sign
     * comes from BIT $A3A5:
     *
     *   selector negative    -> +16
     *   selector nonnegative -> -16
     */
    {
        int16_t sideShift = selectorNegative ? +16 : -16;
        RastanTerrain368CResult side =
            ops->surface368C(setup, sideShift, 0, ops->user);

        if (side.carrySet)
            return make_result(RAST_GROUND_LEAP, 0);
    }

    /*
     * $A36E:
     *   LDA savedInitialWord
     *   AND #$0300
     *   BNE -> class 0
     */
    if ((initial.word & 0x0300u) != 0u)
        return make_result(RAST_GROUND_REVERSE, 0);

    /*
     * Search exactly one or two 32-pixel cells below the original probe.
     *
     * For each $368C result:
     *   AND #$0B00
     *   BNE -> class 0
     *   BCC -> continue search
     *   otherwise -> class 3
     *
     * AND preserves carry, so raw word and carry must remain distinct.
     */
    for (uint16_t level = 1; level <= 2; ++level)
    {
        int16_t yShift = (int16_t)(32 * (int16_t)level);
        RastanTerrain368CResult below =
            ops->surface368C(setup, 0, yShift, ops->user);

        if ((below.word & 0x0B00u) != 0u)
            return make_result(RAST_GROUND_REVERSE, 0);

        if (below.carrySet)
            return make_result(RAST_GROUND_LEDGE_DROP, 0);
    }

    return make_result(RAST_GROUND_REVERSE, 0);
}
