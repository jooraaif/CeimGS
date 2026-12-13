/*
 CeimGS - DOC output interface

 PCM conversion and stereo limiter state and operations.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_DOC_OUTPUT_H
#define CEIMGS_DOC_OUTPUT_H

#include <stdbool.h>
#include <stdint.h>

/* Host mono output: relative master attenuation, 0=full, 15=silent.
 * Not a measured Sound GLU analog transfer curve. */
int16_t CeimGS_DocOutputPcm(int32_t sum, bool q8, uint8_t attenuation);
int32_t CeimGS_DocOutputUnclipped(int32_t sum, bool q8, uint8_t attenuation);

/* Host-only, stereo-linked peak protection. Zero initialization means unity.
 * Attack only on overload; release smoothly toward the accepted mix level.
 * No DOC register, priority, waveform or sequencer changes. */
typedef struct CeimGSDocLimiter
{
    uint32_t gainQ16;
    uint32_t peakPcm;
    uint64_t overloadFrames;
} CeimGSDocLimiter;

void CeimGS_DocProtectFrame(CeimGSDocLimiter *state, int32_t left,
                           int32_t right, int16_t output[2]);

#endif
