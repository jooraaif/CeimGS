/*
 CeimGS - DOC streaming regression tests

 Exercise the production audio request, rendering and interrupt services.
 See LEGAL.md for copyright and licensing information.
*/

#include "music.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

/* Synthetic resources only, passed through the real submit/render/IRQ owners. */
static CeimGSResources fixture;
static CeimGSMusic whole, split;
static int16_t pcm[10725], other[10725];
static const uint16_t bases[6] = {0x7C00,0xD400,0xD800,0xDC00,0xF800,0xFC00};

static void setup(CeimGSMusic *m)
{
    unsigned v;
    memset(m, 0, sizeof(*m));
    m->titleResources = &fixture;
    m->docCandidate = 1;
    m->docIrqCandidate = 1;
    m->sequence.state74 = -1;
    m->sequence.cadenceBE = 5;
    Rastan_SfxInitShippingState(&m->sfx);
    for (v = 0; v < 32; ++v) m->registers[0xA0u + v] = 3;
    memset(m->docRam, 128, sizeof(m->docRam));
}

static int six_slots(void)
{
    unsigned slot;
    setup(&whole); setup(&split);
    memset(fixture.sampledSound, 128, sizeof(fixture.sampledSound));
    for (slot = 0; slot < 6; ++slot) {
        uint16_t token = (uint16_t)(0x0E00u + slot * 0x10u);
        uint8_t *src = fixture.sampledSound + slot * 4096u;
        memset(src, 192, 512);
        memset(src + 512, 160, 512);
        memset(src + 1024, 96, 512);
        memset(src + 1536, 0, 512);
        CeimGS_MusicSampled(token, 0x0808, (uint16_t)(0xFF00u + slot), &whole);
        CeimGS_MusicSampled(token, 0x0808, (uint16_t)(0xFF00u + slot), &split);
        CHECK(whole.sfx.slotWord0[slot] == token + 4);
        CHECK(whole.docRam[bases[slot]] == 192);
        CHECK(whole.docRam[bases[slot] ^ 0x0200u] == 160);
        CHECK(whole.registers[0x40u + 16u + slot * 3u] == 0);
    }
    CHECK(whole.sampledAccepted == 6 && whole.error == 0);
    CeimGS_MusicRender(&whole, pcm, 1191);
    CHECK(whole.sampledChunks == 0 && pcm[0] == 768);
    CeimGS_MusicRender(&whole, pcm + 1191, 1);
    CHECK(whole.sampledChunks == 6 && whole.error == 0);
    CHECK(whole.docIrq.pending == 0u && !whole.docIrq.active);
    for (slot = 0; slot < 6; ++slot) {
        unsigned base = 14u + slot * 3u;
        CHECK(whole.phase[base] == 262240u && whole.phase[base + 1u] == 262240u);
        CHECK(whole.phase[base + 2u] == 192u);
        CHECK(whole.docRam[bases[slot]] == 96);
        CHECK(whole.sfx.slotWord1[slot] == (bases[slot] ^ 0x0200u));
        CHECK(whole.sfx.slotWord0[slot] == 0x0E06u + slot * 0x10u);
    }
    /* 4th half contains a zero marker. All groups retire at fourth timer IRQ. */
    CeimGS_MusicRender(&whole, pcm + 1192, 4767 - 1192);
    CHECK(whole.sampledChunks == 24 && whole.retiredPrefetches == 6);
    CHECK(whole.error == 0 && !whole.docIrq.active && whole.docIrq.pending == 0);
    for (slot = 0; slot < 6; ++slot) {
        unsigned base = 14u + slot * 3u;
        CHECK((int16_t)whole.sfx.slotWord0[slot] < 0);
        CHECK(whole.registers[0xA0u + base] == 3);
        CHECK(whole.registers[0xA1u + base] == 3);
        CHECK(whole.registers[0xA2u + base] == 3);
    }
    CeimGS_MusicRender(&split, other, 17);
    CeimGS_MusicRender(&split, other + 17, 2000);
    CeimGS_MusicRender(&split, other + 2017, 4767 - 2017);
    CHECK(memcmp(pcm, other, 4767u * sizeof(pcm[0])) == 0);
    CHECK(memcmp(whole.phase, split.phase, sizeof(whole.phase)) == 0);
    CHECK(memcmp(whole.registers, split.registers, sizeof(whole.registers)) == 0);
    CHECK(whole.sampledChunks == split.sampledChunks);
    CHECK(whole.retiredPrefetches == split.retiredPrefetches);
    CHECK(whole.irqClock == split.irqClock && split.error == 0);
    return 0;
}

static int end_bank(void)
{
    /* $11EC through $11FE supply ten chunks, with stop in ninth.
       The retiring refill would request absent bank $12. */
    setup(&whole);
    memset(fixture.sampledSound, 128, sizeof(fixture.sampledSound));
    fixture.sampledSound[0x3FC00] = 0;
    CeimGS_MusicSampled(0x11EC, 0xFFFF, 0xFF05, &whole);
    CeimGS_MusicRender(&whole, pcm, 9533);
    CHECK(whole.error == 0 && whole.sampledChunks == 8);
    CHECK(whole.sfx.slotWord0[5] == 0x1200);
    CeimGS_MusicRender(&whole, pcm + 9533, 10725 - 9533);
    CHECK(whole.error == 0 && whole.sampledChunks == 9);
    CHECK(whole.retiredPrefetches == 1 && (int16_t)whole.sfx.slotWord0[5] < 0);
    CHECK(whole.registers[0xBF] == 3);
    return 0;
}

static int wave_ack(void)
{
    setup(&whole); setup(&split);
    split.docIrqCandidate = 0;
    /* Wave completion while second oscillator is one visit behind:
       immediate handler prevents second's last sample, deferred ack
       allows that visit before the reconstructed completion owner. */
    whole.docRam[0] = split.docRam[0] = 192;
    whole.docRam[1] = split.docRam[1] = 0;
    CeimGS_MusicWave(0x0000, 0x0808, 0xFF00, &whole);
    CeimGS_MusicWave(0x0000, 0x0808, 0xFF00, &split);
    whole.phase[14] = split.phase[14] = 512;
    CeimGS_MusicRender(&whole, pcm, 1);
    CeimGS_MusicRender(&split, other, 1);
    CHECK(pcm[0] == 64 && other[0] == 0);
    CHECK(whole.waveCompleted == 1 && split.waveCompleted == 1);
    CHECK(whole.registers[0xAE] == 3 && whole.registers[0xAF] == 3);
    return 0;
}

static int music_ack(void)
{
    setup(&whole); setup(&split);
    split.docIrqCandidate = 0;
    /* Even swap ends, then odd fetches a zero before the IRQ owner reads
       partner control. The original owner must see the halted odd. */
    whole.registers[0xA0] = split.registers[0xA0] = 0x0E;
    whole.registers[0xA1] = split.registers[0xA1] = 0x07;
    whole.registers[0] = split.registers[0] = 128;
    whole.registers[1] = split.registers[1] = 128;
    whole.phase[0] = split.phase[0] = 131072u - 128u;
    whole.registers[0x81] = split.registers[0x81] = 0x20;
    whole.docRam[0x2000] = split.docRam[0x2000] = 0;
    CeimGS_MusicRender(&whole, pcm, 1);
    CeimGS_MusicRender(&split, other, 1);
    CHECK(whole.registers[0x80] == 0x40 && split.registers[0x80] == 0x40);
    CHECK(whole.registers[0xA0] == 7 && split.registers[0xA0] == 6);
    CHECK(whole.registers[0xA1] == 7 && split.registers[0xA1] == 7);
    CHECK(whole.docIrq.pending == 0 && !whole.docIrq.active);
    CeimGS_MusicRender(&whole, pcm, 1);
    CHECK(whole.registers[0xA0] == 6 && whole.phase[0] == 0);
    return 0;
}

static int output_levels(void)
{
    /* Same reconstructed hurt request as play.c, without changing its
       priority, waveform, oscillator frequency or original override. */
    setup(&whole); setup(&split);
    split.docRawWaveLevels = 1;
    CeimGS_MusicWave(0x481B, 0xFFFF, 0x7F04, &whole);
    CeimGS_MusicWave(0x481B, 0xFFFF, 0x7F04, &split);
    CHECK(whole.waveAccepted == 1 && split.waveAccepted == 1);
    CHECK(whole.registers[0x5A] == 31 && whole.registers[0x5B] == 31);
    CHECK(split.registers[0x5A] == 255 && split.registers[0x5B] == 255);
    CHECK(memcmp(&whole.sfx, &split.sfx, sizeof(whole.sfx)) == 0);
    CHECK(memcmp(whole.phase, split.phase, sizeof(whole.phase)) == 0);
    CHECK(memcmp(whole.registers + 0x80, split.registers + 0x80, 128) == 0);
    /* With the raw option, direct route and reconstructed typed route
       receive the same original request (no override active). */
    setup(&whole);
    whole.waveAdapter.sharedState = &whole.sfx;
    whole.waveAdapter.gates.raw2A23 = 1;
    {
        RastanWaveSfxPlan plan;
        size_t i;
        CHECK(Rastan_WaveSfxSubmit(&whole.waveAdapter, 0, 0x481B,
                  0xFFFF, 0x7F04, &plan) == RAST_WAVE_SFX_ACCEPTED);
        for (i = 0; i < plan.docWriteCount; ++i)
            whole.registers[plan.docWrites[i].reg] = plan.docWrites[i].value;
    }
    CHECK(memcmp(whole.registers, split.registers, sizeof(whole.registers)) == 0);
    /* Master scaling never changes a voice or its completion clock. */
    setup(&whole); setup(&split);
    whole.docVolumeResponse = split.docVolumeResponse = 1;
    split.docMasterAttenuation = 9; /* level 6/15 */
    whole.docRam[0] = split.docRam[0] = 192;
    CeimGS_MusicWave(0x0000, 0xFFFF, 0xFF00, &whole);
    CeimGS_MusicWave(0x0000, 0xFFFF, 0xFF00, &split);
    CeimGS_MusicRender(&whole, pcm, 1);
    CeimGS_MusicRender(&split, other, 1);
    CHECK(pcm[0] == 4080 && other[0] == 1632);
    CHECK(memcmp(whole.phase, split.phase, sizeof(whole.phase)) == 0);
    CHECK(memcmp(whole.registers, split.registers, sizeof(whole.registers)) == 0);
    split.docMasterAttenuation = 15;
    CeimGS_MusicRender(&whole, pcm, 1);
    CeimGS_MusicRender(&split, other, 1);
    CHECK(pcm[0] == 4080 && other[0] == 0);
    CHECK(memcmp(whole.phase, split.phase, sizeof(whole.phase)) == 0);
    CHECK(whole.irqClock == split.irqClock);
    return 0;
}

static int sampled_stereo(void)
{
    /* The original sampled plan sends low-byte gain to odd channel 1
       (left), high-byte gain to even channel 0 (right); timer is silent. */
    setup(&whole); setup(&split);
    memset(fixture.sampledSound,128,sizeof(fixture.sampledSound));
    memset(fixture.sampledSound,192,512);
    CeimGS_MusicSampled(0x0E00,0x1008,0xFF00,&whole);
    CeimGS_MusicSampled(0x0E00,0x1008,0xFF00,&split);
    CeimGS_MusicRenderStereo(&whole,pcm,1192);
    CeimGS_MusicRender(&split,other,1192);
    CHECK(whole.sampledChunks==1 && split.sampledChunks==1);
    CHECK(pcm[0]==64 && pcm[1]==128 && other[0]==192);
    CHECK(whole.error==0 && split.error==0);
    CHECK(memcmp(whole.phase,split.phase,sizeof(whole.phase))==0);
    CHECK(memcmp(whole.registers,split.registers,sizeof(whole.registers))==0);
    CHECK(whole.irqClock==split.irqClock);
    return 0;
}

static int stereo_meter(void)
{
    unsigned slot, i;
    setup(&whole); setup(&split);
    whole.docStereoTrace=1;
    whole.docVolumeResponse=split.docVolumeResponse=1;
    /* Six genuine wave submissions, not direct voice injection. Nonzero
       waveform followed by a stop marker. Trace must leave PCM identical. */
    memset(whole.docRam,192,256);
    memset(split.docRam,192,256);
    whole.docRam[100]=split.docRam[100]=0;
    for(slot=0;slot<6;++slot) {
        uint16_t y=(uint16_t)(0xFF00u+slot);
        CeimGS_MusicWave(0x0000,0x8064,y,&whole);
        CeimGS_MusicWave(0x0000,0x8064,y,&split);
        CHECK(whole.stereoMeter.requests[slot]==1);
        CHECK(whole.stereoMeter.lastKind[slot]==2);
        CHECK(whole.stereoMeter.lastLevels[slot]==0x6464);
    }
    CeimGS_MusicRenderStereo(&whole,pcm,600);
    CeimGS_MusicRenderStereo(&split,other,600);
    CHECK(whole.error==0 && split.error==0);
    CHECK(whole.waveCompleted==6 && split.waveCompleted==6);
    CHECK(whole.stereoMeter.frames==600 && split.stereoMeter.frames==0);
    CHECK(memcmp(pcm,other,1200u*sizeof(pcm[0]))==0);
    CHECK(memcmp(whole.phase,split.phase,sizeof(whole.phase))==0);
    CHECK(memcmp(whole.registers,split.registers,sizeof(whole.registers))==0);
    CHECK(whole.irqClock==split.irqClock);
    for(i=0;i<600;++i)CHECK(pcm[2u*i]==pcm[2u*i+1u]);
    for(slot=0;slot<6;++slot) {
        unsigned g=slot+1u;
        CHECK(whole.stereoMeter.absMix[g][0]>0);
        CHECK(whole.stereoMeter.absMix[g][0]==whole.stereoMeter.absMix[g][1]);
        CHECK(whole.stereoMeter.unequalFrames[g]==0);
    }
    /* A real packed sampled request intentionally favors the right side.
       The meter must report it rather than silently center it. */
    setup(&whole);whole.docStereoTrace=1;
    memset(fixture.sampledSound,128,sizeof(fixture.sampledSound));
    memset(fixture.sampledSound,192,512);
    CeimGS_MusicSampled(0x0E00,0x1008,0xFF00,&whole);
    CeimGS_MusicRenderStereo(&whole,pcm,1192);
    CHECK(whole.stereoMeter.frames==1192);
    CHECK(whole.stereoMeter.lastKind[0]==1);
    CHECK(whole.stereoMeter.lastLevels[0]==0x1008);
    CHECK(whole.stereoMeter.absMix[1][0]==UINT64_C(1192)*512u);
    CHECK(whole.stereoMeter.absMix[1][1]==UINT64_C(1192)*1024u);
    CHECK(whole.stereoMeter.unequalFrames[1]==1192);
    CHECK(whole.sampledChunks==1 && whole.error==0);
    return 0;
}

static int heartbeat_death(void)
{
    static CeimGSSession session;
    unsigned accepted;
    setup(&whole);
    memset(&session,0,sizeof(session));
    session.resources=&fixture;
    whole.session=&session;
    whole.docRawWaveLevels=1;
    memset(whole.docRam+0xE000u,192,4096u);
    whole.docRam[0]=192u;
    CeimGS_MusicWave(RASTAN_HEALTH_WAVE_A,0xFFFFu,RASTAN_HEALTH_WAVE_Y,&whole);
    CeimGS_MusicWave(0x0000u,0xFFFFu,0xFF00u,&whole);
    CHECK(whole.sfx.slotWord0[5]==0x24E0u && whole.waveAccepted==2u);
    CeimGS_MusicRenderProfileLevels(&whole,pcm,1,true,10u,10u);
    CHECK(pcm[0]==4080 && pcm[1]==4080);
    session.heartbeatSuppressed=1u;
    accepted=whole.waveAccepted;
    CeimGS_MusicWave(RASTAN_HEALTH_WAVE_A,0xFFFFu,RASTAN_HEALTH_WAVE_Y,&whole);
    CHECK(whole.waveAccepted==accepted);
    CeimGS_MusicRenderProfileLevels(&whole,pcm,1,true,10u,10u);
    CHECK(whole.registers[0xBDu]==3u && whole.registers[0xBEu]==3u && whole.registers[0xBFu]==3u);
    CHECK((int16_t)whole.sfx.slotWord0[5]<0 && (int16_t)whole.sfx.slotWord0[0]>=0);
    CHECK(pcm[0]==2040 && pcm[1]==2040);
    /* A different sound in slot5 must survive death. */
    CeimGS_MusicWave(0x0000u,0xFFFFu,0xFF05u,&whole);
    CeimGS_MusicRenderProfileLevels(&whole,pcm,1,true,10u,10u);
    CHECK((int16_t)whole.sfx.slotWord0[5]>=0);
    CHECK(whole.registers[0xBDu]==0x1Au && whole.registers[0xBEu]==2u);
    session.heartbeatSuppressed=0u;
    /* Equal/lower priority policy remains the original; use a fresh free
     * slot for the next life just as the real audio initialization does. */
    Rastan_SfxInitShippingState(&whole.sfx);
    CeimGS_MusicWave(RASTAN_HEALTH_WAVE_A,0xFFFFu,RASTAN_HEALTH_WAVE_Y,&whole);
    CHECK(whole.sfx.slotWord0[5]==0x24E0u);
    return 0;
}

int main(void)
{
    CHECK(heartbeat_death() == 0);
    CHECK(stereo_meter() == 0);
    CHECK(sampled_stereo() == 0);
    CHECK(output_levels() == 0);
    CHECK(music_ack() == 0);
    CHECK(six_slots() == 0);
    CHECK(end_bank() == 0);
    CHECK(wave_ack() == 0);
    puts("Production DOC IRQ: six sample slots, oscillator 31, retirement, wave ack passed");
    return 0;
}
