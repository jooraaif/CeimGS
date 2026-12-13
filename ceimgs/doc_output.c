/*
 CeimGS - DOC audio output

 PCM normalization, attenuation and stereo-linked peak protection.
 See LEGAL.md for copyright and licensing information.
*/

#include "doc_output.h"

int32_t CeimGS_DocOutputUnclipped(int32_t sum, bool q8, uint8_t attenuation)
{
    const int32_t divisor = q8 ? 2048 : 8;
    int32_t pcm;

    /* Preserve prior full-scale normalization and signed truncation exactly.
     * At lower levels, scale the unclipped mix, not individual oscillators. */
    if (attenuation == 0u)
        pcm = sum / divisor;
    else if (attenuation >= 15u)
        pcm = 0;
    else
        pcm = (int32_t)(((int64_t)sum * (15u - attenuation)) /
                        (15 * divisor));

    return pcm;
}

int16_t CeimGS_DocOutputPcm(int32_t sum, bool q8, uint8_t attenuation)
{
    int32_t pcm = CeimGS_DocOutputUnclipped(sum, q8, attenuation);

    if (pcm > 32767)
        pcm = 32767;
    if (pcm < -32768)
        pcm = -32768;

    return (int16_t)pcm;
}

void CeimGS_DocProtectFrame(CeimGSDocLimiter *state, int32_t left,
                           int32_t right, int16_t output[2])
{
    const uint32_t unity = UINT32_C(65536);
    const uint32_t ceiling = UINT32_C(32767);
    uint32_t a = (uint32_t)(left < 0 ? -(int64_t)left : left);
    uint32_t b = (uint32_t)(right < 0 ? -(int64_t)right : right);

    /* One gain for both output channels protects the stereo image.
     * Independent channel clipping would distort their relative balance. */
    uint32_t peak = a > b ? a : b;
    uint32_t gain = state->gainQ16 != 0u ? state->gainQ16 : unity;

    if (peak > state->peakPcm)
        state->peakPcm = peak;

    /* Approximately 78 ms release time constant at 26320 frames/sec.
     * Retain unity exactly in passages which have not overloaded. */
    if (gain < unity)
    {
        uint32_t rise = (unity - gain) / 2048u;
        gain += rise != 0u ? rise : 1u;
    }

    if (peak > ceiling)
    {
        uint32_t needed = (uint32_t)(((uint64_t)ceiling * unity) / peak);
        ++state->overloadFrames;
        if (gain > needed)
            gain = needed;
    }

    state->gainQ16 = gain;

    if (gain == unity)
    {
        output[0] = (int16_t)left;
        output[1] = (int16_t)right;
    }
    else
    {
        output[0] = (int16_t)(((int64_t)left * gain) / unity);
        output[1] = (int16_t)(((int64_t)right * gain) / unity);
    }
}
