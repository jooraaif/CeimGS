/*
 CeimGS - Production DOC regression tests

 Exercise the integrated audio backend with controlled oscillator state.
 See LEGAL.md for copyright and licensing information.
*/

#include "music.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static CeimGSMusic whole, split, legacy;

static void setup(CeimGSMusic *m, int candidate)
{
    unsigned v;
    memset(m, 0, sizeof(*m));
    m->docCandidate = candidate;
    m->sequence.state74 = -1;
    m->sequence.cadenceBE = 5;
    for (v = 0; v < 32; ++v) m->registers[0xA0u + v] = 3;
    memset(m->docRam, 128, sizeof(m->docRam));
    /* One active effect oscillator, 256-byte table, 512 phase units/byte. */
    m->registers[0x0E] = 128;
    m->registers[0x4E] = 8;
    m->registers[0xAE] = 0;
    m->phase[14] = 131072u - 512u;
    m->docRam[255] = 192;
    m->docRam[0] = 64;
}

static int music_start_level(void)
{
    int16_t pcm;
    setup(&whole, 1); setup(&split, 1);
    whole.registers[0xAE] = split.registers[0xAE] = 3;
    whole.docMusicStartVolume = 96;
    split.docMusicStartVolume = 64;
    whole.sequence.state74 = split.sequence.state74 = 3;
    whole.sequence.ptr72 = split.sequence.ptr72 = 0x1000;
    whole.sequence.countdown76 = split.sequence.countdown76 = 1;
    /* Start pair 0, frequency table byte offset 0x20, duration 1;
       next command is the original ramp for pair 0. */
    whole.titleBank03[0x1000] = split.titleBank03[0x1000] = 0;
    whole.titleBank03[0x1001] = split.titleBank03[0x1001] = 0x20;
    whole.titleBank03[0x1002] = split.titleBank03[0x1002] = 1;
    whole.titleBank03[0x1003] = split.titleBank03[0x1003] = 0x80;
    whole.titleBank03[0x1004] = split.titleBank03[0x1004] = 1;
    whole.irqClock = split.irqClock = CEIMGS_AUDIO_RATE - 240u;
    CeimGS_MusicRender(&whole, &pcm, 1);
    CeimGS_MusicRender(&split, &pcm, 1);
    CHECK(whole.error == 0 && split.error == 0);
    CHECK(whole.registers[0x40] == 96 && whole.registers[0x41] == 96);
    CHECK(split.registers[0x40] == 64 && split.registers[0x41] == 64);
    CHECK(whole.commands.rampAccumulator[0] == 0x6000);
    CHECK(split.commands.rampAccumulator[0] == 0x4000);
    CHECK(whole.sequence.ptr72 == 0x1003 && split.sequence.ptr72 == 0x1003);
    CHECK(memcmp(whole.phase, split.phase, sizeof(whole.phase)) == 0);
    whole.irqClock = split.irqClock = CEIMGS_AUDIO_RATE - 240u;
    CeimGS_MusicRender(&whole, &pcm, 1);
    CeimGS_MusicRender(&split, &pcm, 1);
    CHECK(whole.registers[0x40] == 48 && split.registers[0x40] == 32);
    CHECK(whole.commands.rampDelta[0] == 0xFF90 && split.commands.rampDelta[0] == 0xFF90);
    CHECK(whole.sequence.ptr72 == 0x1005 && split.sequence.ptr72 == 0x1005);
    return 0;
}

static int stereo_routing(void)
{
    int16_t stereo[2*513+1], partitioned[2*513], mono[513];
    unsigned mode, i;
    for (mode=0; mode<2; ++mode) {
        CeimGSMusic *states[] = {&whole,&split,&legacy};
        for (i=0; i<3; ++i) {
            CeimGSMusic *m=states[i];
            setup(m, (int)mode);
            m->registers[0xAE]=3;
            m->registers[0xA0]=0x10; /* odd channel, left */
            m->registers[0xA1]=0x00; /* even channel, right */
            m->registers[0x40]=m->registers[0x41]=8;
            m->registers[0x80]=0x01;
            m->registers[0x81]=0x02;
            m->docRam[0x100]=192;
            m->docRam[0x200]=96;
        }
        stereo[2*513]=12345;
        CeimGS_MusicRenderStereo(&whole, stereo, 513);
        CeimGS_MusicRenderStereo(&split, partitioned, 3);
        CeimGS_MusicRenderStereo(&split, partitioned+6, 510);
        CeimGS_MusicRender(&legacy, mono, 513);
        CHECK(stereo[2*513]==12345);
        CHECK(memcmp(stereo, partitioned, sizeof(partitioned)) == 0);
        for (i=0; i<513; ++i) {
            CHECK(stereo[2*i]==64 && stereo[2*i+1]==-32);
            CHECK(mono[i]==32);
        }
        CHECK(memcmp(whole.phase, legacy.phase, sizeof(whole.phase))==0);
        CHECK(memcmp(whole.registers, legacy.registers, sizeof(whole.registers))==0);
        CHECK(whole.irqClock==legacy.irqClock && whole.irqClock==split.irqClock);
        whole.musicMuted=1;
        CeimGS_MusicRenderStereo(&whole, stereo, 1);
        CHECK(stereo[0]==0 && stereo[1]==0);
    }
    return 0;
}

static int live_profile_switch(void)
{
    int16_t switched[2*513+1], stereo[2*513], mono[513];
    unsigned i;
    CeimGSMusic *states[]={&whole,&split,&legacy};
    for(i=0;i<3;++i) {
        CeimGSMusic *m=states[i];
        setup(m,1);
        m->docIrqCandidate=1;
        m->docVolumeResponse=1;
        m->docMusicStartVolume=128;
        m->registers[0xAE]=3;
        m->registers[0xA0]=0x10;
        m->registers[0xA1]=0x00;
        m->registers[0x40]=m->registers[0x41]=128;
        m->registers[0x80]=0x01;
        m->registers[0x81]=0x02;
        m->registers[0]=m->registers[1]=128;
        memset(m->docRam+0x100,192,256);
        memset(m->docRam+0x200,96,256);
    }
    switched[2*513]=12345;
    CeimGS_MusicRenderProfile(&whole,switched,200,true);
    CeimGS_MusicRenderProfile(&whole,switched+400,113,false);
    CeimGS_MusicRenderProfile(&whole,switched+626,200,true);
    CeimGS_MusicRenderStereo(&split,stereo,513);
    CeimGS_MusicRender(&legacy,mono,513);
    CHECK(switched[2*513]==12345);
    for(i=0;i<513;++i) {
        if(i>=200 && i<313)
            CHECK(switched[2*i]==mono[i]/2 && switched[2*i+1]==mono[i]/2);
        else
            CHECK(switched[2*i]==stereo[2*i] && switched[2*i+1]==stereo[2*i+1]);
    }
    CHECK(whole.error==0 && split.error==0 && legacy.error==0);
    CHECK(memcmp(whole.phase,split.phase,sizeof(whole.phase))==0);
    CHECK(memcmp(whole.phase,legacy.phase,sizeof(whole.phase))==0);
    CHECK(memcmp(whole.registers,split.registers,sizeof(whole.registers))==0);
    CHECK(memcmp(&whole.sequence,&split.sequence,sizeof(whole.sequence))==0);
    CHECK(whole.docIrq.pending==split.docIrq.pending && whole.docIrq.active==split.docIrq.active);
    CHECK(whole.irqClock==split.irqClock && whole.irqClock==legacy.irqClock);
    CHECK(whole.docMusicStartVolume==128);
    CeimGS_MusicRenderProfile(&whole,switched,0,false);
    CHECK(whole.irqClock==split.irqClock);
    whole.musicMuted=1;
    CeimGS_MusicRenderProfile(&whole,switched,1,false);
    CHECK(switched[0]==0 && switched[1]==0);
    return 0;
}

static int profile_mono_headroom(void)
{
    int16_t original[2], enhanced[2], historical;
    unsigned i, nonlinear, sign;
    for(nonlinear=0u;nonlinear<2u;++nonlinear) {
        for(sign=0u;sign<2u;++sign) {
            CeimGSMusic *states[]={&whole,&split,&legacy};
            for(i=0u;i<3u;++i) {
                CeimGSMusic *m=states[i];
                unsigned v;
                setup(m,1);
                m->docVolumeResponse=(int)nonlinear;
                /* Six centered pairs at full gain: old sum clips, each
                 * stereo channel and the new average remain unclipped. */
                for(v=0u;v<32u;++v)m->registers[0xA0u+v]=3;
                for(v=14u;v<26u;++v) {
                    m->registers[0xA0u+v]=(uint8_t)((v&1u)?0x10u:0u);
                    m->registers[0x40u+v]=255u;
                    m->registers[v]=0u;
                    m->phase[v]=0u;
                }
                m->docRam[0]=(uint8_t)(sign?1u:255u);
            }
            CeimGS_MusicRenderProfile(&whole,original,1,false);
            CeimGS_MusicRenderProfile(&split,enhanced,1,true);
            CeimGS_MusicRender(&legacy,&historical,1);
            CHECK(historical==(sign?-32768:32767));
            CHECK(original[0]==(sign?-24288:24288));
            CHECK(original[0]==original[1]);
            CHECK(original[0]==enhanced[0] && original[1]==enhanced[1]);
            CHECK(memcmp(whole.phase,split.phase,sizeof(whole.phase))==0);
            CHECK(memcmp(whole.registers,split.registers,sizeof(whole.registers))==0);
            CHECK(whole.irqClock==split.irqClock && whole.irqClock==legacy.irqClock);
        }
    }
    return 0;
}

static int profile_volume_controls(void)
{
    int16_t full[2], musicOnly[2], sfxOnly[2], silent[2], mono[2], legacyPcm[2];
    unsigned i;
    CeimGSMusic *states[]={&whole,&split,&legacy};
    for(i=0u;i<3u;++i) {
        CeimGSMusic *m=states[i];
        setup(m,1);
        m->registers[0xAE]=3;
        /* One music voice on left, one centered SFX pair. Static samples
         * isolate bus gain and ensure the renderer still visits all voices. */
        m->registers[0xA0]=0x10;
        m->registers[0x40]=64;
        m->registers[0x80]=1;
        m->docRam[0x100]=192;
        m->registers[0xAE]=0x10;
        m->registers[0xAF]=0;
        m->registers[0x4E]=m->registers[0x4F]=64;
        m->registers[0x80+14]=m->registers[0x80+15]=2;
        m->registers[14]=m->registers[15]=0;
        m->phase[14]=0;
        m->docRam[0x200]=192;
    }
    CeimGS_MusicRenderProfileLevels(&whole,full,1,true,10u,10u);
    CeimGS_MusicRenderProfile(&split,legacyPcm,1,true);
    CeimGS_MusicRenderProfileLevels(&legacy,mono,1,false,10u,10u);
    CHECK(full[0]==1024 && full[1]==512);
    CHECK(memcmp(full,legacyPcm,sizeof(full))==0);
    CHECK(mono[0]==691 && mono[1]==691); /* music 256 + SFX 435 */
    CHECK(memcmp(whole.phase,split.phase,sizeof(whole.phase))==0);
    CHECK(memcmp(whole.registers,legacy.registers,sizeof(whole.registers))==0);
    CeimGS_MusicRenderProfileLevels(&whole,musicOnly,1,true,5u,0u);
    CeimGS_MusicRenderProfileLevels(&split,sfxOnly,1,true,0u,5u);
    CeimGS_MusicRenderProfileLevels(&legacy,silent,1,false,0u,0u);
    CHECK(musicOnly[0]==256 && musicOnly[1]==0);
    CHECK(sfxOnly[0]==256 && sfxOnly[1]==256);
    CHECK(silent[0]==0 && silent[1]==0);
    CHECK(whole.irqClock==split.irqClock && whole.irqClock==legacy.irqClock);
    CHECK(memcmp(whole.registers,legacy.registers,sizeof(whole.registers))==0);
    CHECK(memcmp(whole.phase,legacy.phase,sizeof(whole.phase))==0);
    return 0;
}

static int profile_overload(void)
{
    int16_t a[8],b[8],raw[8];
    CeimGSMusic *states[]={&whole,&split,&legacy};
    for(unsigned i=0u;i<3u;++i) {
        CeimGSMusic *m=states[i];
        setup(m,1);
        m->docVolumeResponse=1;
        for(unsigned v=0u;v<32u;++v)m->registers[0xA0u+v]=3u;
        /* Controlled simultaneous voices: four centered SFX pairs and
         * twelve music oscillators on the left. Stress headroom, not a
         * claim about the original game's waveform correlations. */
        for(unsigned v=0u;v<12u;++v) {
            m->registers[0xA0u+v]=0x10u;
            m->registers[0x40u+v]=128u;
            m->registers[v]=0u;m->phase[v]=0u;
        }
        for(unsigned slot=0u;slot<4u;++slot) {
            unsigned base=14u+slot*3u;
            m->registers[0xA0u+base]=0x10u;
            m->registers[0xA1u+base]=0u;
            m->registers[0x40u+base]=m->registers[0x41u+base]=255u;
            m->registers[base]=m->registers[base+1u]=0u;
            m->phase[base]=m->phase[base+1u]=0u;
        }
        m->docRam[0]=255u;
    }
    CeimGS_MusicRenderProfileLevels(&whole,a,4,true,10u,10u);
    CeimGS_MusicRenderProfileLevels(&split,b,1,true,10u,10u);
    CeimGS_MusicRenderProfileLevels(&split,b+2,3,true,10u,10u);
    CeimGS_MusicRenderStereo(&legacy,raw,4);
    CHECK(whole.outputLimiter.overloadFrames==4u &&
          whole.outputLimiter.peakPcm>32767u);
    CHECK(a[0]>32760 && a[0]<=32767 && a[1]<raw[1] && a[1]>0);
    CHECK(raw[0]==32767 && raw[1]==16192);
    CHECK(memcmp(a,b,sizeof(a))==0);
    CHECK(memcmp(whole.phase,legacy.phase,sizeof(whole.phase))==0);
    CHECK(memcmp(whole.registers,legacy.registers,sizeof(whole.registers))==0);
    CHECK(whole.irqClock==legacy.irqClock && whole.error==0u);
    return 0;
}

int main(void)
{
    int16_t a[513], b[513], c[5];
    unsigned i;
    setup(&whole, 1); setup(&split, 1); setup(&legacy, 0);
    CeimGS_MusicRender(&whole, a, 513);
    CeimGS_MusicRender(&split, b, 3);
    CeimGS_MusicRender(&split, b + 3, 256);
    CeimGS_MusicRender(&split, b + 259, 254);
    CHECK(whole.error == 0 && split.error == 0);
    CHECK(memcmp(a, b, sizeof(a)) == 0);
    CHECK(memcmp(whole.phase, split.phase, sizeof(whole.phase)) == 0);
    CHECK(whole.irqClock == split.irqClock);
    CHECK(whole.sequence.cadenceBE == split.sequence.cadenceBE);
    for (i = 0; i < 4; ++i) CHECK(a[i] == 64);
    CHECK(a[4] == -64);
    CHECK(whole.phase[14] == 509u * 128u);
    CeimGS_MusicRender(&legacy, c, 5);
    CHECK(c[0] == 64 && c[1] == -64);
    CHECK(legacy.phase[14] != 128u);
    /* Zero termination takes precedence over boundary completion. */
    setup(&whole, 1);
    whole.docRam[255] = 0;
    CeimGS_MusicRender(&whole, a, 1);
    CHECK(a[0] == 0 && (whole.registers[0xAE] & 1u));
    /* One-shot end occurs at phase crossing, not first visit to last byte. */
    setup(&whole, 1);
    whole.registers[0xAE] = 2;
    CeimGS_MusicRender(&whole, a, 3);
    CHECK(!(whole.registers[0xAE] & 1u));
    CeimGS_MusicRender(&whole, a, 1);
    CHECK(whole.registers[0xAE] & 1u);
    /* Legacy pair handoff still occurs, but only at the corrected boundary. */
    setup(&whole, 1);
    whole.registers[0xAE] = 6;
    whole.registers[0xAF] = 7;
    CeimGS_MusicRender(&whole, a, 3);
    CHECK((whole.registers[0xAF] & 1u) && !(whole.registers[0xAE] & 1u));
    CeimGS_MusicRender(&whole, a, 1);
    CHECK((whole.registers[0xAE] & 1u) && !(whole.registers[0xAF] & 1u));
    /* Music odd completion must not rewind a running even partner. */
    setup(&whole, 1); setup(&legacy, 0);
    whole.registers[0xAE] = legacy.registers[0xAE] = 3;
    whole.registers[0xA0] = legacy.registers[0xA0] = 6;
    whole.registers[0xA1] = legacy.registers[0xA1] = 6;
    whole.registers[0] = legacy.registers[0] = 128;
    whole.registers[1] = legacy.registers[1] = 128;
    whole.phase[0] = legacy.phase[0] = 1024;
    whole.phase[1] = legacy.phase[1] = 131072u - 128u;
    CeimGS_MusicRender(&whole, a, 1);
    CeimGS_MusicRender(&legacy, c, 1);
    CHECK(whole.phase[0] == 1152 && !(whole.registers[0xA0] & 1u));
    CHECK(whole.registers[0xA1] & 1u);
    CHECK(legacy.phase[0] == 0);
    /* Even completion likewise preserves an already active odd partner. */
    setup(&whole, 1);
    whole.registers[0xAE] = 3;
    whole.registers[0xA0] = whole.registers[0xA1] = 6;
    whole.registers[0] = whole.registers[1] = 128;
    whole.registers[0x40] = 8;
    whole.phase[0] = 131072u - 128u;
    whole.phase[1] = 1024;
    CeimGS_MusicRender(&whole, a, 1);
    CHECK(whole.phase[1] == 1152 && (whole.registers[0xA0] & 1u));
    /* Odd ends after even's visit; even arms on the next visit,
       produces nothing on that visit and plays on the following one. */
    whole.phase[1] = 131072u - 128u;
    CeimGS_MusicRender(&whole, a, 1);
    CHECK((whole.registers[0xA0] & 1u) && (whole.registers[0xA1] & 1u));
    CeimGS_MusicRender(&whole, a, 1);
    CHECK(a[0] == 0 && !(whole.registers[0xA0] & 1u) && whole.phase[0] == 0);
    CeimGS_MusicRender(&whole, a, 1);
    CHECK(a[0] == -64 && whole.phase[0] == 128);
    /* Actual reconstructed music IRQ owner: even $0E, odd $07.
       Even end starts odd and reprograms even to pointer $40/cfg $12.
       A later odd zero must not restart this already running even. */
    setup(&whole, 1);
    whole.registers[0xAE] = 3;
    whole.registers[0xA0] = 0x0E;
    whole.registers[0xA1] = 0x07;
    whole.registers[0] = whole.registers[1] = 128;
    whole.phase[0] = 131072u - 128u;
    CeimGS_MusicRender(&whole, a, 1);
    CHECK(whole.registers[0x80] == 0x40 && whole.registers[0xC0] == 0x12);
    CHECK(whole.registers[0xA0] == 6 && whole.registers[0xA1] == 6);
    CHECK(whole.phase[0] == 0 && whole.phase[1] == 128);
    whole.docRam[0] = 0;
    CeimGS_MusicRender(&whole, a, 1);
    CHECK(whole.phase[0] == 128 && !(whole.registers[0xA0] & 1u));
    CHECK(whole.registers[0xA1] & 1u);
    /* New analogue response is independent of phase candidate selection. */
    setup(&whole, 1); setup(&split, 1); setup(&legacy, 0);
    whole.docVolumeResponse = split.docVolumeResponse = 1;
    whole.registers[0x4E] = split.registers[0x4E] = legacy.registers[0x4E] = 64;
    CeimGS_MusicRender(&whole, a, 513);
    CeimGS_MusicRender(&split, b, 7);
    CeimGS_MusicRender(&split, b + 7, 506);
    CHECK(a[0] == 299 && a[4] == -299);
    CHECK(memcmp(a, b, sizeof(a)) == 0);
    CHECK(memcmp(whole.phase, split.phase, sizeof(whole.phase)) == 0);
    CHECK(whole.irqClock == split.irqClock);
    legacy.docVolumeResponse = 1;
    CeimGS_MusicRender(&legacy, c, 1);
    CHECK(c[0] == 299);
    /* Gain alone must not change the oscillator, IRQ, or envelope state. */
    setup(&whole, 1); setup(&split, 1);
    whole.docVolumeResponse = 1;
    whole.registers[0x4E] = split.registers[0x4E] = 64;
    CeimGS_MusicRender(&whole, a, 513);
    CeimGS_MusicRender(&split, b, 513);
    CHECK(b[0] == 512 && a[0] == 299);
    CHECK(memcmp(whole.phase, split.phase, sizeof(whole.phase)) == 0);
    CHECK(memcmp(whole.registers, split.registers, sizeof(whole.registers)) == 0);
    CHECK(whole.irqClock == split.irqClock && whole.error == split.error);
    /* Register zero is silent; quiet nonzero register has signed leakage. */
    setup(&whole, 1); whole.docVolumeResponse = 1;
    whole.registers[0x4E] = 0;
    CeimGS_MusicRender(&whole, a, 1); CHECK(a[0] == 0);
    whole.registers[0x4E] = 8;
    CeimGS_MusicRender(&whole, a, 1); CHECK(a[0] == -8);
    /* Real $0C37 envelope runs unchanged before the PCM conversion. */
    setup(&whole, 1); setup(&split, 1);
    whole.docVolumeResponse = 1;
    whole.registers[0xAE] = split.registers[0xAE] = 3;
    whole.registers[0xA0] = split.registers[0xA0] = 0;
    whole.registers[0x40] = split.registers[0x40] = 64;
    whole.docRam[0] = split.docRam[0] = 192;
    whole.titleBank03[0x0F00] = split.titleBank03[0x0F00] = 0x40;
    whole.titleBank03[0x0F0D] = split.titleBank03[0x0F0D] = 0x90;
    whole.titleBank03[0x0F0E] = split.titleBank03[0x0F0E] = 0xFF;
    whole.irqClock = split.irqClock = CEIMGS_AUDIO_RATE - 240u;
    CeimGS_MusicRender(&whole, a, 1);
    CeimGS_MusicRender(&split, b, 1);
    CHECK(whole.registers[0x40] == 63 && split.registers[0x40] == 63);
    CHECK(a[0] == 291 && b[0] == 504);
    CHECK(memcmp(whole.titleBank03, split.titleBank03, sizeof(whole.titleBank03)) == 0);
    whole.musicMuted = 1;
    CeimGS_MusicRender(&whole, a, 1); CHECK(a[0] == 0);
    /* All 32 voices at full gain: saturate after accumulation, not per voice. */
    setup(&whole, 1); whole.docVolumeResponse = 1;
    for (i = 0; i < 32; ++i) {
        whole.registers[0xA0 + i] = 0;
        whole.registers[0x40 + i] = 255;
        whole.registers[i] = 0;
        whole.phase[i] = 0;
    }
    whole.docRam[0] = 255;
    CeimGS_MusicRender(&whole, a, 1); CHECK(a[0] == 32767);
    whole.docRam[0] = 1;
    CeimGS_MusicRender(&whole, a, 1); CHECK(a[0] == -32768);
    CHECK(music_start_level() == 0);
    CHECK(stereo_routing() == 0);
    CHECK(live_profile_switch() == 0);
    CHECK(profile_mono_headroom() == 0);
    CHECK(profile_volume_controls() == 0);
    CHECK(profile_overload() == 0);
    puts("Production DOC candidate: PCM, blocks, zero, loop, pairs, gain, envelope and stereo passed");
    return 0;
}
