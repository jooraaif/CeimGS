/*
 CeimGS - Music and sound playback

 Software DOC playback for reconstructed music and wave effects.
 Existing MAME ES5503 attribution is retained below.
 See LEGAL.md for copyright and licensing information.
*/

/* Software DOC register arithmetic checked against MAME ES5503 (BSD-3-Clause,
 * R. Belmont): github.com/mamedev/mame/blob/master/src/devices/sound/es5503.cpp.
 * This is a limited music and wave-effect backend, not full IIgs hardware emulation. */
#include "music.h"
#include "doc_phase.h"
#include "doc_volume.h"
#include "doc_output.h"

#ifndef CEIMGS_DOC_CANDIDATE
#define CEIMGS_DOC_CANDIDATE 0
#endif
#ifndef CEIMGS_DOC_VOLUME_RESPONSE
#define CEIMGS_DOC_VOLUME_RESPONSE 0
#endif
#ifndef CEIMGS_DOC_IRQ_CANDIDATE
#define CEIMGS_DOC_IRQ_CANDIDATE 0
#endif
#ifndef CEIMGS_DOC_MASTER_LEVEL
#define CEIMGS_DOC_MASTER_LEVEL 15
#endif
#ifndef CEIMGS_DOC_RAW_WAVE_LEVELS
#define CEIMGS_DOC_RAW_WAVE_LEVELS 0
#endif
#ifndef CEIMGS_DOC_MUSIC_VOLUME
#define CEIMGS_DOC_MUSIC_VOLUME 64
#endif
#ifndef CEIMGS_DOC_STEREO_TRACE
#define CEIMGS_DOC_STEREO_TRACE 0
#endif
#include "progression/rastan_progression.h"
#include "rastan_audio_sequence_init.h"
#include "rastan_doc_irq_handlers.h"
#include <string.h>

static void doc_write(CeimGSMusic *m, uint8_t reg, uint8_t value)
{
    if ((reg & 0xE0u) == 0xA0u && (m->registers[reg] & 1u) && !(value & 1u))
        m->phase[reg & 31u] = 0u;
    if (m->docIrqCandidate && (reg & 0xE0u) == 0xA0u)
        CeimGS_DocIrqControlWrite(&m->docIrq, reg & 31u);
    m->registers[reg] = value;
}

static uint8_t audio_read(uint32_t a, void *user)
{
    CeimGSMusic *m = user;
    if (m->session != NULL)
        return CeimGS_SessionRead8(a, m->session);
    if ((a >> 16u) == 2u)
        return m->titleResources->resident02[a & 65535u];
    if ((a >> 16u) == 3u)
        return m->titleBank03[a & 65535u];
    return 0u;
}

static void audio_write(uint32_t a, uint8_t value, void *user)
{
    CeimGSMusic *m = (CeimGSMusic *)user;
    if (a == 0xE1C03Eu)
        m->selected = value;
    else if (a == 0xE1C03Du)
        doc_write(m, m->selected, value);
    else if (m->session != NULL)
        CeimGS_SessionWrite8(a, value, m->session);
    else if ((a >> 16u) == 3u)
        m->titleBank03[a & 65535u] = value;
}

static uint16_t command(RastanScanlineState *s, void *user)
{
    CeimGSMusic *m = (CeimGSMusic *)user;
    RastanAudioCommandResult result;
    uint32_t a = ((uint32_t)((uint16_t)s->state74 & 255u) << 16u) | s->ptr72;
    unsigned i, slot;
    /* $0C6C publishes the same ramp lanes subsequently read by $0C37. */
    for (slot = 0u; slot < 7u; ++slot)
    {
        uint32_t x = 0x030EFFu + slot * 2u, d = 0x030F0Du + slot * 2u;
        m->commands.rampAccumulator[slot] = (uint16_t)(audio_read(x, m) | ((uint16_t)audio_read(x + 1u, m) << 8u));
        m->commands.rampDelta[slot] = (uint16_t)(audio_read(d, m) | ((uint16_t)audio_read(d + 1u, m) << 8u));
    }
    if (!Rastan_AudioCommandExecute(audio_read(a, m), audio_read(a + 1u, m), 0xFFu, m->docMusicStartVolume, &m->commands, &result))
    {
        m->error = 1u;
        return 1u;
    }
    for (i = 0u; i < result.writeCount; ++i)
        doc_write(m, result.writes[i].address, result.writes[i].value);
    slot = result.pairRegisterOffset / 2u;
    if (slot < 7u)
    {
        uint16_t v = m->commands.rampAccumulator[slot], d = m->commands.rampDelta[slot];
        audio_write(0x030EFFu + slot * 2u, (uint8_t)v, m);
        audio_write(0x030F00u + slot * 2u, (uint8_t)(v >> 8u), m);
        audio_write(0x030F0Du + slot * 2u, (uint8_t)d, m);
        audio_write(0x030F0Eu + slot * 2u, (uint8_t)(d >> 8u), m);
    }
    ++m->commandCount;
    return result.streamAdvance;
}

static void copy_sample(CeimGSMusic *m, uint16_t token, uint16_t destination)
{
    unsigned bank = token >> 8u, offset = (token & 255u) << 8u;
    if (bank == 2u && offset <= 65024u)
    {
        memcpy(m->docRam + destination, (m->session != NULL ? m->session->resources : m->titleResources)->resident02 + offset, 512u);
        return;
    }
    if (m->session != NULL && (bank == 4u || bank == 5u) && (bank - 4u) * 65536u + offset + 512u <= sizeof(m->session->resources->stageSet))
    {
        memcpy(m->docRam + destination, m->session->resources->stageSet + (bank - 4u) * 65536u + offset, 512u);
        return;
    }
    if (bank < 0x0Eu || bank > 0x11u || (bank == 0x11u && offset > 65024u))
    {
        m->error = 3u;
        return;
    }
    memcpy(m->docRam + destination, (m->session != NULL ? m->session->resources : m->titleResources)->sampledSound+
        (bank - 0x0Eu) * 65536u + offset, 512u);
}

static void copy_chunk(unsigned slot, void *user)
{
    CeimGSMusic *m = user;
    uint16_t token = m->sfx.slotWord0[slot];
    /* Released $03:0302 toggles the half-buffer and advances two pages. */
    /* Original $086E tail prefetch precedes testing the second base's halt
     * bit. Once that oscillator is halted the same IRQ stops all three voices;
     * the prefetched half has no consumer and the next submit overwrites both.
     * Skip that unobservable copy rather than read past the loaded SOUND3 bank
     * (the short $11EC call reaches token $1200 on its retiring IRQ). */
    if ((m->registers[0xA0u + 14u + slot * 3u + 1u] & 1u) == 0u)
        copy_sample(m, token, m->sfx.slotWord1[slot]);
    else
        ++m->retiredPrefetches;
    m->sfx.slotWord1[slot] ^= 0x0200u;
    m->sfx.slotWord0[slot] = (uint16_t)(token + 2u);
    ++m->sampledChunks;
}

static void meter_request(CeimGSMusic *m, unsigned slot, uint16_t a, uint16_t levels, uint8_t kind)
{
    if (m->docStereoTrace && slot < 6u)
    {
        CeimGSDocStereoMeter *meter = &m->stereoMeter;
        meter->lastA[slot] = a;
        meter->lastLevels[slot] = levels;
        meter->lastKind[slot] = kind;
        ++meter->requests[slot];
    }
}

static void sampled_sink(uint16_t d, RastanSfxResult result, const RastanSfxPlan *plan, void *user)
{
    CeimGSMusic *m = user;
    size_t i;
    (void)d;
    if (result != RAST_SFX_ACCEPTED)
        return;
    for (i = 0; i < plan->copyCount; ++i)
        copy_sample(m, (uint16_t)((plan->copies[i].sourceBank << 8u) | (plan->copies[i].sourceAddress >> 8u)), plan->copies[i].docDestination);
    for (i = 0; i < plan->docWriteCount; ++i)
        doc_write(m, plan->docWrites[i].reg, plan->docWrites[i].value);
    meter_request(m, plan->slot, plan->rawA, plan->effectiveX, 1u);
    ++m->sampledAccepted;
    if (plan->copyCount > 0u && plan->copies[0].sourceBank == 0x10u && plan->copies[0].sourceAddress == 0x9100u)
        ++m->pickupSamples;
    if (plan->copyCount > 0u && plan->copies[0].sourceBank == 0x11u && plan->copies[0].sourceAddress == 0xDA00u)
        ++m->breakSamples;
}

static void wave_sink(uint16_t d, RastanWaveSfxResult result, const RastanWaveSfxPlan *plan, void *user)
{
    CeimGSMusic *m = user;
    size_t i;
    (void)d;
    if (result != RAST_WAVE_SFX_ACCEPTED)
        return;
    for (i = 0; i < plan->docWriteCount; ++i)
        doc_write(m, plan->docWrites[i].reg, plan->docWrites[i].value);
    meter_request(m, plan->slot, plan->rawA, (uint16_t)((plan->effectiveX & 255u) * 257u), 2u);
    ++m->waveAccepted;
}

void CeimGS_MusicSampled(uint16_t a, uint16_t x, uint16_t y, void *user)
{
    CeimGSMusic *m = user;
    RastanSfxRawAdapter adapter;
    RastanSfxPlan plan;
    size_t i;
    memset(&adapter, 0, sizeof(adapter));
    adapter.state = &m->sfx;
    adapter.gates.raw2A23 = 1u;
    adapter.gates.raw2A1F = 0xFFFFu;
    adapter.gates.raw9D2B = (uint16_t)(audio_read(0x029D2Bu, m) | ((uint16_t)audio_read(0x029D2Cu, m) << 8u));
    if (Rastan_SfxSubmit(&adapter, 0u, a, x, y, &plan) != RAST_SFX_ACCEPTED)
        return;
    for (i = 0; i < plan.copyCount; ++i)
        copy_sample(m, (uint16_t)((plan.copies[i].sourceBank << 8u) | (plan.copies[i].sourceAddress >> 8u)), plan.copies[i].docDestination);
    for (i = 0; i < plan.docWriteCount; ++i)
        doc_write(m, plan.docWrites[i].reg, plan.docWrites[i].value);
    meter_request(m, plan.slot, plan.rawA, plan.effectiveX, 1u);
    ++m->sampledAccepted;
    if (a == 0x1091u)
        ++m->pickupSamples;
    if (a == 0x11DAu)
        ++m->breakSamples;
}
/* Reuse the reconstructed original IRQ owners at host acknowledgement. */
static void service_voice_irq(CeimGSMusic *m, unsigned voice)
{
    unsigned other = voice ^ 1u;
    {
        unsigned slot;
        if (Rastan_DocIrqIsSfxTailOscillator((uint8_t)voice, &slot))
        {
            Rastan_SfxIrqState state;
            Rastan_DocWritePlan plan;
            bool freed;
            size_t i;
            memcpy(state.slotWord0, m->sfx.slotWord0, sizeof(state.slotWord0));
            if (Rastan_DocIrqHandleSfxTail((uint8_t)voice, m->registers[0xA0u + voice - 1u], &state, copy_chunk, m, &plan, &freed))
            {
                /* copy_chunk advances the live slot; only a freeing tail
                 * publishes the IRQ owner's negative completion marker. */
                if (freed)
                    m->sfx.slotWord0[slot] = state.slotWord0[slot];
                for (i = 0; i < plan.writeCount; ++i)
                    doc_write(m, plan.writes[i].reg, plan.writes[i].value);
            }
        }
    }
    if (voice >= 14u)
    {
        Rastan_SfxIrqState state;
        Rastan_DocWritePlan plan;
        size_t i;
        memcpy(state.slotWord0, m->sfx.slotWord0, sizeof(state.slotWord0));
        if (Rastan_DocIrqPlanSfxBaseCompletion((uint8_t)voice, &state, &plan))
        {
            for (i = 0; i < plan.writeCount; ++i)
                doc_write(m, plan.writes[i].reg, plan.writes[i].value);
            memcpy(m->sfx.slotWord0, state.slotWord0, sizeof(state.slotWord0));
            ++m->waveCompleted;
        }
    }
    if (voice <= 12u && !(voice & 1u))
    {
        Rastan_DocWritePlan plan;
        size_t i;
        if (Rastan_DocIrqPlanPhasePairCompletion((uint8_t)voice, m->registers[0xA0u + other], &plan))
            for (i = 0u; i < plan.writeCount; ++i)
                doc_write(m, plan.writes[i].reg, plan.writes[i].value);
    }
}

static void halt_voice(CeimGSMusic *m, unsigned voice, bool zero)
{
    uint8_t ctl = m->registers[0xA0u + voice];
    unsigned mode = (ctl >> 1u) & 3u, other = voice ^ 1u;
    unsigned size = (m->registers[0xC0u + voice] >> 3u) & 7u;
    unsigned shift = 9u + (m->registers[0xC0u + voice] & 7u)-size;
    if (mode != 0u || zero)
        m->registers[0xA0u + voice] |= 1u;
    else if (!m->docCandidate)
        m->phase[voice] -= ((256u << size)-1u) << shift;
    if (mode == 3u)
    {
        if (!m->docCandidate || voice >= 14u)
        {
            m->registers[0xA0u + other] &= 0xFEu;
            m->phase[other] = 0u;
        }
        else if (!(voice & 1u) && (m->registers[0xA0u + other] & 1u))
        {
            /* Music pair: even completion starts a halted odd partner.
             * Never rewind an already running partner. Odd completion
             * leaves the even oscillator to its own scan visit.
             * Reference: DOCGRADE observations in MAME ES5503 v3. */
            /* Internal hardware start is not a CPU control write. */
            m->registers[0xA0u + other] &= 0xFEu;
            m->phase[other] = 0u;
        }
    }
    if (ctl & 8u)
    {
        if (m->docIrqCandidate)
            CeimGS_DocIrqRaise(&m->docIrq, voice);
        else
            service_voice_irq(m, voice);
    }
}
/* The heartbeat is wave $E024 in slot 5. Its active token is $24E0;
 * check both identity words so a later sampled/wave replacement in the same
 * slot is never cut off. Leave the other five SFX groups and music alone. */
static void stop_dead_heartbeat(CeimGSMusic *m)
{
    const unsigned slot = RASTAN_HEALTH_WAVE_Y & 0xFFu;
    const unsigned base = 14u + slot * 3u;
    if (m->session == NULL || !m->session->heartbeatSuppressed)
        return;
    if (m->sfx.slotWord0[slot] != 0x24E0u ||
        m->sfx.slotWord1[slot] != RASTAN_HEALTH_WAVE_A)
        return;
    for (unsigned i = 0u; i < 3u; ++i)
        doc_write(m, (uint8_t)(0xA0u + base + i), 3u);
    m->sfx.slotWord0[slot] |= 0xFF00u;
}

static void end_irq_slot(CeimGSMusic *m, unsigned slot)
{
    if (m->docIrqCandidate)
    {
        int voice = CeimGS_DocIrqEndSlot(&m->docIrq, slot);
        if (voice >= 0)
            service_voice_irq(m, (unsigned)voice);
    }
}

void CeimGS_MusicWave(uint16_t a, uint16_t x, uint16_t y, void *user)
{
    CeimGSMusic *m = (CeimGSMusic *)user;
    RastanWaveSfxRawAdapter adapter;
    RastanWaveSfxPlan plan;
    size_t i;
    if (a == RASTAN_HEALTH_WAVE_A && m->session != NULL &&
       m->session->heartbeatSuppressed)return;
    memset(&adapter, 0, sizeof(adapter));
    adapter.sharedState = &m->sfx;
    /* Native sound-effects option enabled; retain retail priority and override. */
    adapter.gates.raw2A23 = 1u;
    adapter.gates.raw9D2B = (uint16_t)(audio_read(0x029D2Bu, m) |
        ((uint16_t)audio_read(0x029D2Cu, m) << 8u));
    m->lastWaveA = a;
    /* User mix preference: heartbeat at 3/16 of original gain; hurt and landing at 1/8. */
    if (!m->docRawWaveLevels &&
       (a == RASTAN_HEALTH_WAVE_A || a == 0x481Bu || a == 0x4412u)) {
        uint16_t volume = a == RASTAN_HEALTH_WAVE_A ? (uint16_t)((x & 255u) * 3u / 16u) : (uint16_t)((x & 255u) / 8u);
        x = (uint16_t)(volume | (volume << 8u));
    }
    if (Rastan_WaveSfxSubmit(&adapter, 0u, a, x, y, &plan) != RAST_WAVE_SFX_ACCEPTED)
        return;
    for (i = 0; i < plan.docWriteCount; ++i)
        doc_write(m, plan.docWrites[i].reg, plan.docWrites[i].value);
    meter_request(m, plan.slot, plan.rawA, (uint16_t)((plan.effectiveX & 255u) * 257u), 2u);
    ++m->waveAccepted;
}

void CeimGS_MusicInitFrontend(CeimGSMusic *m, CeimGSResources *resources, uint16_t sampledA)
{
    unsigned i;
    memset(m, 0, sizeof(*m));
    m->titleResources = resources;
    m->docCandidate = CEIMGS_DOC_CANDIDATE;
    m->docVolumeResponse = CEIMGS_DOC_VOLUME_RESPONSE;
    m->docIrqCandidate = CEIMGS_DOC_IRQ_CANDIDATE;
    m->docMasterAttenuation = (uint8_t)(15 - CEIMGS_DOC_MASTER_LEVEL);
    m->docRawWaveLevels = CEIMGS_DOC_RAW_WAVE_LEVELS;
    m->docMusicStartVolume = (uint8_t)CEIMGS_DOC_MUSIC_VOLUME;
    m->docStereoTrace = CEIMGS_DOC_STEREO_TRACE;
    memcpy(m->titleBank03, resources->resident03, 65536u);
    memcpy(m->docRam, resources->sound1, sizeof(m->docRam));
    for (i = 0u; i < 32u; ++i)
        m->registers[0xA0u + i] = 3u;
    Rastan_SfxInitShippingState(&m->sfx);
    m->sequence.state74 = -1;
    /* Released startup $02:0060-$006C after TITLE: A=$0E00 X=$FFFF
     * Y=$FF00 / JSL $03:0087. COIN sample bank $0E is already loaded. */
    CeimGS_MusicSampled(sampledA, 0xFFFFu, 0xFF00u, m);
}

void CeimGS_MusicInitTitle(CeimGSMusic *m, CeimGSResources *resources)
{ CeimGS_MusicInitFrontend(m, resources, 0x0E00u); }
void CeimGS_MusicInit(CeimGSMusic *m, CeimGSSession *session)
{
    Rastan_AudioSequenceState state;
    Rastan_AudioSequenceInitPlan plan;
    uint16_t scb[4] = {0u, 0u, 0u, 0u}; size_t i;
    uint32_t start, tail;
    /* Terminal phase12 has a story sequence, not a thirteenth gameplay
     * descriptor. Select its published $03:3FDE override BEFORE indexing. */
    if (session->audioSequenceOverride != 0u)
    {
        start = session->audioSequenceOverride;
        tail = 0xFFFF0000u;
    }
    else if (session->newGame.phaseIndex < 12u)
    {
        start = g_rastanPhases[session->newGame.phaseIndex].primaryDataPtr;
        tail = g_rastanPhases[session->newGame.phaseIndex].secondaryDataPtr;
    }
    else
    {
        memset(m, 0, sizeof(*m));
        m->error = 1u;
        return;
    }
    memset(m, 0, sizeof(*m));
    m->session = session;
    m->docCandidate = CEIMGS_DOC_CANDIDATE;
    m->docVolumeResponse = CEIMGS_DOC_VOLUME_RESPONSE;
    m->docIrqCandidate = CEIMGS_DOC_IRQ_CANDIDATE;
    m->docMasterAttenuation = (uint8_t)(15 - CEIMGS_DOC_MASTER_LEVEL);
    m->docRawWaveLevels = CEIMGS_DOC_RAW_WAVE_LEVELS;
    m->docMusicStartVolume = (uint8_t)CEIMGS_DOC_MUSIC_VOLUME;
    m->docStereoTrace = CEIMGS_DOC_STEREO_TRACE;
    memcpy(m->docRam, session->resources->sound1, sizeof(m->docRam));
    for (i = 0u; i < 32u; ++i)
        m->registers[0xA0u + i] = 3u;
    Rastan_SfxInitShippingState(&m->sfx);
    m->sampledAdapter.state = &m->sfx;
    m->sampledAdapter.gates.raw2A23 = 1u;
    m->sampledAdapter.gates.raw2A1F = 0xFFFFu;
    m->sampledAdapter.sink = sampled_sink;
    m->sampledAdapter.sinkUser = m;
    m->sampledAdapter.gates.raw9D2B = (uint16_t)(audio_read(0x029D2Bu, m) | ((uint16_t)audio_read(0x029D2Cu, m) << 8u));
    m->waveAdapter.sharedState = &m->sfx;
    m->waveAdapter.gates.raw2A23 = 1u;
    m->waveAdapter.gates.raw9D2B = m->sampledAdapter.gates.raw9D2B;
    m->waveAdapter.sink = wave_sink;
    m->waveAdapter.sinkUser = m;
    m->services.sampled = &m->sampledAdapter;
    m->services.wave = &m->waveAdapter;
    session->audioServices = &m->services;
    session->waveSound = CeimGS_MusicWave;
    session->waveSoundUser = m;
    session->sampledSound = CeimGS_MusicSampled;
    if (!Rastan_BuildAudioSequenceInit((uint16_t)start, (uint16_t)(start >> 16u), audio_read(start, m), 0u, 0u, scb, &state, &plan))
    {
        m->error = 1u;
        return;
    }
    m->sequence.ptr72 = state.streamPointerLow;
    m->sequence.state74 = (int16_t)state.packedBankState;
    m->sequence.countdown76 = state.eventCountdown;
    m->sequence.cadenceBE = (int16_t)state.cadenceCounter;
    session->audioSamplesRendered = 0u;
    session->audioSequenceCursor = m->sequence.ptr72;
    session->audioSequenceEnded = (unsigned)(m->sequence.state74 < 0);
    for (i = 0u; i < plan.controlWriteCount; ++i)
        doc_write(m, plan.controlWrites[i].reg, plan.controlWrites[i].value);
    /* Original phase-0 tail publishes $03:11E1 as the repeating stream. */
    audio_write(0x030EFBu, (uint8_t)tail, m); audio_write(0x030EFCu, (uint8_t)(tail >> 8u), m);
    audio_write(0x030EFDu, (uint8_t)(tail >> 16u), m);
    audio_write(0x030EFEu, (uint8_t)(tail >> 24u), m);
    for (i = 0u; i < 14u; ++i)
        audio_write(0x030F0Du + (uint32_t)i, 0u, m);
}

void CeimGS_MusicSetMixMode(CeimGSMusic *m, int musicEnabled, int continuePrompt)
{
    if (m != NULL)
        m->musicMuted = !musicEnabled || continuePrompt;
}
/* Share the actual voice contribution between PCM and the optional meter;
 * do not perform a second oscillator visit or measure clipped output. */
static void mix_voice(CeimGSMusic *m, int32_t mix[2][2], int32_t (*groups)[2],
                      unsigned voice, unsigned channel, uint8_t value)
{
    int32_t contribution;
    if (voice < 14u && m->musicMuted)
        return;
    contribution = ((int32_t)value - 128)*(m->docVolumeResponse ?
        CeimGS_DocVolumeQ8(m->registers[0x40u + voice]) : (int32_t)m->registers[0x40u + voice]);
    mix[voice < 14u ? 0u : 1u][channel] += contribution;
    if (groups != NULL)
        groups[voice < 14u ? 0u : 1u + (voice - 14u) / 3u][channel] += contribution;
}

static void meter_frame(CeimGSDocStereoMeter *meter, int32_t groups[7][2])
{
    unsigned g, c;
    ++meter->frames;
    for (g = 0u; g < 7u; ++g)
    {
        if (groups[g][0] != groups[g][1])
            ++meter->unequalFrames[g];
        for (c = 0u; c < 2u; ++c)
        {
            int32_t v = groups[g][c];
            meter->absMix[g][c] += (uint64_t)(v < 0 ? -(int64_t)v : v);
        }
    }
}
/* Per-bus gain is applied to the completed mix, never the original DOC registers. */
static int32_t mix_gain(int32_t sample, unsigned permille)
{
    return permille == 1000u ? sample : (int32_t)(((int64_t)sample*permille) / 1000);
}

static void render_pcm(CeimGSMusic *m, int16_t *samples, size_t count, bool stereo, bool averageMono, unsigned musicGain, unsigned sfxGain, bool protectOutput)
{
    size_t n;
    RastanScanlineHooks hooks = {audio_read, audio_write, NULL, command, m};
    int32_t groups[7][2];
    int32_t (*trace)[2] = (stereo && m->docStereoTrace) ? groups : NULL;
    if (count != 0u)
        stop_dead_heartbeat(m);
    for (n = 0u; n < count; ++n)
    {
        int32_t mix[2][2] = {{0, 0}, {0, 0}}; unsigned v;
        if (trace != NULL)
            memset(groups, 0, sizeof(groups));
        /* Four original SCB interrupt rows per nominal 60 Hz video frame.
         * This output-clock mapping is experimental pending IIgs comparison. */
        m->irqClock += 240u;
        if (m->irqClock >= CEIMGS_AUDIO_RATE)
        {
            RastanScanlineStepResult result;
            m->irqClock -= CEIMGS_AUDIO_RATE;
            if (!Rastan_ScanlineAudioStep0AB0(&m->sequence, &hooks, &result))
                m->error = 2u;
        }
        for (v = 0u; v < 32u && !m->error; ++v)
        {
            uint8_t ctl = m->registers[0xA0u + v], cfg = m->registers[0xC0u + v], value;
            /* Apple IIgs TN19: odd channel IDs left, even right. The original
             * control byte is captured at fetch, before any completion IRQ. */
            unsigned channel = stereo && !(ctl & 0x10u) ? 1u : 0u;
            unsigned size = (cfg >> 3u) & 7u, shift = 9u + (cfg & 7u)-size;
            uint32_t index, base;
            uint16_t frequency = (uint16_t)(m->registers[v] | ((uint16_t)m->registers[0x20u + v] << 8u));
            if (ctl & 1u)
            {
                /* A halted even music swap oscillator can be armed on its
                 * own visit once its odd swap partner is halted. It does
                 * not contribute PCM until its next visit. Only the
                 * mode used by Rastan's music pairs is modeled here. */
                if (m->docCandidate && v < 14u && !(v & 1u) && (ctl & 7u) == 7u &&
                   (m->registers[0xA0u + v + 1u] & 7u) == 7u) {
                    uint32_t startPhase = 0u;
                    CeimGSDocPhaseStep start = CeimGS_DocPhaseTick(
                        m->registers[0x80u + v], cfg, 0u, &startPhase, m->docRam);
                    if (start.sample != 0u)
                    {
                        m->registers[0xA0u + v] = (uint8_t)(ctl & 0xFEu);
                        m->phase[v] = 0u;
                    }
                }
                end_irq_slot(m, v);
                continue;
            }
            if (m->docCandidate)
            {
                CeimGSDocPhaseStep step = CeimGS_DocPhaseTick(
                    m->registers[0x80u + v], cfg, frequency, &m->phase[v], m->docRam);
                value = step.sample;
                if (value == 0u)
                    halt_voice(m, v, true);
                else
                {
                    mix_voice(m, mix, trace, v, channel, value);
                    if (step.wrapped)
                        halt_voice(m, v, false);
                }
            }
            else
            {
                index = m->phase[v] >> shift;
                base = ((uint32_t)m->registers[0x80u + v] << 8u)&~((256u << size)-1u);
                value = m->docRam[(base + (index & ((256u << size)-1u))) & 65535u];
                m->phase[v] += frequency;
                if (value == 0u)
                    halt_voice(m, v, true);
                else
                {
                    mix_voice(m, mix, trace, v, channel, value);
                    if (index >= (256u << size)-1u)
                        halt_voice(m, v, false);
                }
            }
            end_irq_slot(m, v);
        }
        /* Two refresh slots follow the 32 voice visits; oscillator 31
         * can acknowledge here without inventing a 33rd oscillator. */
        if (!m->error)
        {
            end_irq_slot(m, 32u);
            end_irq_slot(m, 33u);
        }
        if (trace != NULL)
            meter_frame(&m->stereoMeter, groups);
        /* Master output scales the summed, unclipped PCM; oscillator state is unchanged. */
        {
            int32_t left = mix_gain(mix[0][0], musicGain)+mix_gain(mix[1][0], sfxGain);
            if (stereo)
            {
                int32_t right = mix_gain(mix[0][1], musicGain)+mix_gain(mix[1][1], sfxGain);
                if (protectOutput)
                {
                    CeimGS_DocProtectFrame(&m->outputLimiter,
                        CeimGS_DocOutputUnclipped(left, m->docVolumeResponse != 0, m->docMasterAttenuation),
                        CeimGS_DocOutputUnclipped(right, m->docVolumeResponse != 0, m->docMasterAttenuation),
                        samples + 2u*n);
                }
                else
                {
                    samples[2u*n] = CeimGS_DocOutputPcm(left, m->docVolumeResponse != 0, m->docMasterAttenuation);
                    samples[2u*n + 1u] = CeimGS_DocOutputPcm(right, m->docVolumeResponse != 0, m->docMasterAttenuation);
                }
            }
            else
            {
                /* Live ORIGINAL averages before limiting; historical mono
                 * retains the previous full sum and raw saturation. */
                int32_t sum = averageMono ? left / 2 : left;
                if (protectOutput)
                {
                    int16_t pair[2];
                    int32_t pcm = CeimGS_DocOutputUnclipped(sum, m->docVolumeResponse != 0, m->docMasterAttenuation);
                    CeimGS_DocProtectFrame(&m->outputLimiter, pcm, pcm, pair);
                    samples[n] = pair[0];
                }
                else
                    samples[n] = CeimGS_DocOutputPcm(sum, m->docVolumeResponse != 0, m->docMasterAttenuation);
            }
        }
    }
    if (m->session != NULL)
    {
        m->session->audioSamplesRendered += (uint64_t)count;
        m->session->audioSequenceCursor = m->sequence.ptr72;
        m->session->audioSequenceEnded = (unsigned)(m->sequence.state74 < 0);
    }
}

void CeimGS_MusicRender(CeimGSMusic *m, int16_t *samples, size_t count)
{
    render_pcm(m, samples, count, false, false, 1000u, 1000u, false);
}

void CeimGS_MusicRenderStereo(CeimGSMusic *m, int16_t *interleaved, size_t frames)
{
    render_pcm(m, interleaved, frames, true, false, 1000u, 1000u, false);
}

void CeimGS_MusicRenderProfile(CeimGSMusic *m, int16_t *interleaved, size_t frames, bool enhanced)
{
    size_t i;
    if (enhanced)
    {
        render_pcm(m, interleaved, frames, true, false, 1000u, 1000u, true);
        return;
    }
    render_pcm(m, interleaved, frames, false, true, 1000u, 1000u, true);
    /* Expand the level-matched mono result backwards in the same buffer.
     * One oscillator visit and one clock advance per frame. */
    for (i = frames; i > 0u; --i)
    {
        int16_t sample = interleaved[i - 1u];
        interleaved[2u*(i - 1u)] = sample;
        interleaved[2u*(i - 1u)+1u] = sample;
    }
}

void CeimGS_MusicRenderProfileLevels(CeimGSMusic *m, int16_t *interleaved, size_t frames, bool enhanced, unsigned musicLevel, unsigned sfxLevel)
{
    size_t i;
    if (musicLevel > 10u)
        musicLevel = 10u;
    if (sfxLevel > 10u)
        sfxLevel = 10u;
    /* Listening trim requested after A/B: ORIGINAL effects were estimated
     * 15-20% louder. 85% is a host preference, not a DOC hardware constant. */
    render_pcm(m, interleaved, frames, enhanced, !enhanced,
               musicLevel * 100u, sfxLevel*(enhanced ? 100u : 85u), true);
    if (!enhanced)
        for (i = frames; i > 0u; --i)
        {
        int16_t sample = interleaved[i - 1u];
        interleaved[2u*(i - 1u)] = sample;
        interleaved[2u*(i - 1u)+1u] = sample;
    }
}

void CeimGS_MusicCommandFeedback(CeimGSMusic *m)
{
    /* Existing weapon pickup $03:0087 request, including its sample/volume. */
    CeimGS_MusicSampled(0x1091u, 0xFFFFu, 0xFF00u, m);
}
