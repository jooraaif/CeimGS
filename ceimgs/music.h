/*
 CeimGS - Music and sound interface

 Playback state, oscillator integration and host audio diagnostics.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_MUSIC_H
#define CEIMGS_MUSIC_H

#include "session.h"
#include "doc_irq.h"
#include "doc_output.h"
#include "rastan_scanline_audio.h"
#include "rastan_audio_command.h"
#include "rastan_wave_sfx_service.h"

#define CEIMGS_AUDIO_RATE 26320u
/* Opt-in stereo diagnostic, not part of game/oscillator state.
 * Group 0 is music; groups 1..6 are the six SFX slots.
 * Magnitudes are sums of absolute pre-clipping mixer values per frame. */
typedef struct CeimGSDocStereoMeter
{
    uint64_t frames;
    uint64_t absMix[7][2], unequalFrames[7];
    uint16_t lastA[6], lastLevels[6];
    uint8_t lastKind[6]; /* 1 sampled, 2 wavetable */
    unsigned requests[6];
} CeimGSDocStereoMeter;

/* Experimental software DOC output; game sequence owners remain reconstructed C. */
typedef struct CeimGSMusic
{
    CeimGSSession *session;
    CeimGSResources *titleResources;
    uint8_t titleBank03[65536];
    RastanScanlineState sequence;
    RastanAudioCommandState commands;
    uint8_t registers[256], selected;
    uint32_t phase[32], irqClock;
    uint8_t docRam[65536];
    unsigned sampledAccepted, sampledChunks, retiredPrefetches;
    unsigned pickupSamples, breakSamples;
    RastanSfxState sfx;
    RastanSfxRawAdapter sampledAdapter;
    RastanWaveSfxRawAdapter waveAdapter;
    RastanAudioServices services;
    unsigned error, commandCount, waveAccepted, waveCompleted;
    uint16_t lastWaveA;
    int musicMuted;
    int docCandidate; /* opt-in phase-boundary candidate, not full hardware mode */
    int docVolumeResponse; /* independent hardware-derived gain candidate */
    int docIrqCandidate; /* independent scan-level IRQ scheduling candidate */
    CeimGSDocIrq docIrq;
    uint8_t docMasterAttenuation; /* 0 is accepted full-scale output */
    int docRawWaveLevels; /* bypass optional port-only direct wave attenuation */
    uint8_t docMusicStartVolume; /* port-selected DP $C0 input; retail value unresolved */
    int docStereoTrace;
    CeimGSDocStereoMeter stereoMeter;
    CeimGSDocLimiter outputLimiter; /* live host output only */
} CeimGSMusic;

void CeimGS_MusicInitFrontend(CeimGSMusic *music, CeimGSResources *resources, uint16_t sampledA);
void CeimGS_MusicInitTitle(CeimGSMusic *music, CeimGSResources *resources);
void CeimGS_MusicInit(CeimGSMusic *music, CeimGSSession *session);
void CeimGS_MusicSetMixMode(CeimGSMusic *music, int musicEnabled, int continuePrompt);
void CeimGS_MusicWave(uint16_t a, uint16_t x, uint16_t y, void *music);
void CeimGS_MusicSampled(uint16_t a, uint16_t x, uint16_t y, void *music);
void CeimGS_MusicRender(CeimGSMusic *music, int16_t *samples, size_t count);
/* Both render entry points take frame counts, not scalar PCM sample counts. */
void CeimGS_MusicRenderStereo(CeimGSMusic *music, int16_t *interleaved, size_t frames);
/* Native two-channel device; ORIGINAL duplicates the pre-clipping mono average.
 * Switching output profile does not restart or modify the DOC sequencer. */
void CeimGS_MusicRenderProfile(CeimGSMusic *music, int16_t *interleaved, size_t frames, bool enhanced);
/* User listening controls, 0..10 each; no DOC register changes. */
void CeimGS_MusicRenderProfileLevels(CeimGSMusic *music, int16_t *interleaved, size_t frames, bool enhanced, unsigned musicLevel, unsigned sfxLevel);
/* Host command acknowledgement: same sampled cue as Battle Axe pickup. */
void CeimGS_MusicCommandFeedback(CeimGSMusic *music);

#endif
