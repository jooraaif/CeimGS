/*
 CeimGS - Audio command dispatch interface

 Declarations and interfaces for the reconstructed routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_AUDIO_COMMAND_H
#define RASTAN_AUDIO_COMMAND_H

#include <stddef.h>
#include <stdint.h>

#define RASTAN_AUDIO_FREQ_TABLE_BYTES 256u
#define RASTAN_AUDIO_DOC_WRITE_MAX 16u

typedef struct RastanAudioDocWrite
{
    uint8_t address;
    uint8_t value;
} RastanAudioDocWrite;

typedef enum RastanAudioCommandKind
{
    RASTAN_AUDIO_COMMAND_START_PAIR = 0,
    RASTAN_AUDIO_COMMAND_RAMP_PAIR = 1
} RastanAudioCommandKind;

typedef struct RastanAudioCommandState
{
    uint16_t rampAccumulator[128];
    uint16_t rampDelta[128];
} RastanAudioCommandState;

typedef struct RastanAudioCommandResult
{
    RastanAudioCommandKind kind;
    uint8_t commandByte;
    uint8_t pairRegisterOffset;
    uint8_t parameterByte;
    uint8_t streamAdvance;
    uint16_t frequencyWord;
    RastanAudioDocWrite writes[RASTAN_AUDIO_DOC_WRITE_MAX];
    size_t writeCount;
} RastanAudioCommandResult;

extern const uint8_t g_rastanAudioFrequencyTable[RASTAN_AUDIO_FREQ_TABLE_BYTES];

int Rastan_AudioCommandExecute(uint8_t commandByte,
                                    uint8_t nextStreamByte,
                                    uint8_t musicEnableLow,
                                    uint8_t rawDpC0Low,
                                    RastanAudioCommandState *state,
                                    RastanAudioCommandResult *result);

#endif
