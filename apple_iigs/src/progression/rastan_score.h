/*
 CeimGS - Score calculation interface

 Types and declarations for score calculation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SCORE_H
#define RASTAN_SCORE_H

#include <stdint.h>

enum
{
    RASTAN_SCORE_AWARD_PC = 0x3498,
    RASTAN_EXTRA_LIFE_PROGRESS_DP = 0x0064,
    RASTAN_EXTRA_LIFE_THRESHOLD = 0x02EE
};

typedef struct RastanScoreState
{
    uint32_t score;
    uint16_t extraLifeProgress;
    int16_t reserveLives;
} RastanScoreState;

/*
 * Final-retail RASTAN1 common score-award behavior at $02:3498.
 * necklaceActive corresponds to timer $45E9 being non-negative.
 */
uint16_t Rastan_EffectiveScoreAward(uint16_t baseAward, int necklaceActive);

/*
 * Adds score and advances the separate extra-life accumulator.
 * Returns 1 when this award grants a reserve life, otherwise 0.
 */
int Rastan_AwardScore(RastanScoreState *state,
                      uint16_t baseAward,
                      int necklaceActive);

#endif
