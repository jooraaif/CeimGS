/*
 CeimGS - Score calculation

 Reconstruct native score updates and award arithmetic.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_score.h"

uint16_t Rastan_EffectiveScoreAward(uint16_t baseAward, int necklaceActive)
{
    return necklaceActive ? (uint16_t)(baseAward << 1) : baseAward;
}

int Rastan_AwardScore(RastanScoreState *state,
                      uint16_t baseAward,
                      int necklaceActive)
{
    uint16_t award;

    if (state == 0)
        return 0;

    award = Rastan_EffectiveScoreAward(baseAward, necklaceActive);
    state->score += award;
    state->extraLifeProgress = (uint16_t)(state->extraLifeProgress + award);

    /* Final retail $02:34AE..$34B9 performs one threshold subtraction per award. */
    if (state->extraLifeProgress >= RASTAN_EXTRA_LIFE_THRESHOLD)
    {
        state->extraLifeProgress =
            (uint16_t)(state->extraLifeProgress - RASTAN_EXTRA_LIFE_THRESHOLD);
        ++state->reserveLives;
        return 1;
    }

    return 0;
}
