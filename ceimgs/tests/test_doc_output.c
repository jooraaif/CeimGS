/*
 CeimGS - DOC output regression tests

 Verify PCM normalization, attenuation and stereo peak protection.
 See LEGAL.md for copyright and licensing information.
*/

#include "doc_output.h"
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    unsigned a;
    for (a = 0; a <= 15; ++a) {
        CHECK(CeimGS_DocOutputPcm(12000, false, (uint8_t)a) == (int16_t)(100 * (15 - (int)a)));
        CHECK(CeimGS_DocOutputPcm(-12000, false, (uint8_t)a) == (int16_t)(-100 * (15 - (int)a)));
        CHECK(CeimGS_DocOutputPcm(12000 * 256, true, (uint8_t)a) == (int16_t)(100 * (15 - (int)a)));
        CHECK(CeimGS_DocOutputPcm(-12000 * 256, true, (uint8_t)a) == (int16_t)(-100 * (15 - (int)a)));
    }
    CHECK(CeimGS_DocOutputPcm(7, false, 0) == 0);
    CHECK(CeimGS_DocOutputPcm(-7, false, 0) == 0);
    CHECK(CeimGS_DocOutputPcm(2047, true, 0) == 0);
    CHECK(CeimGS_DocOutputPcm(-2047, true, 0) == 0);
    CHECK(CeimGS_DocOutputPcm(400000, false, 0) == 32767);
    CHECK(CeimGS_DocOutputPcm(-400000, false, 0) == -32768);
    CHECK(CeimGS_DocOutputPcm(400000, false, 9) == 20000);
    CHECK(CeimGS_DocOutputPcm(-400000, false, 9) == -20000);
    CHECK(CeimGS_DocOutputPcm(265297920, true, 14) == 8636);
    CHECK(CeimGS_DocOutputPcm(-265297920, true, 14) == -8636);
    CHECK(CeimGS_DocOutputPcm(265297920, true, 15) == 0);
    {
        CeimGSDocLimiter limiter={0};
        int16_t pair[2];
        CHECK(CeimGS_DocOutputUnclipped(400000,false,0)==50000);
        CeimGS_DocProtectFrame(&limiter,12345,-20000,pair);
        CHECK(pair[0]==12345 && pair[1]==-20000 && limiter.gainQ16==65536u);
        CHECK(limiter.overloadFrames==0u);
        CeimGS_DocProtectFrame(&limiter,50000,-25000,pair);
        CHECK(pair[0]>32760 && pair[0]<=32767 && pair[1]==-pair[0]/2);
        CHECK(limiter.overloadFrames==1u && limiter.peakPcm==50000u);
        {
            uint32_t old=limiter.gainQ16;
            CeimGS_DocProtectFrame(&limiter,-10000,5000,pair);
            CHECK(limiter.gainQ16>old && limiter.gainQ16<65536u);
            CHECK(pair[0]<0 && pair[1]==-pair[0]/2);
        }
        for(unsigned i=0u;i<20000u;++i)
            CeimGS_DocProtectFrame(&limiter,-10000,5000,pair);
        CHECK(limiter.gainQ16==65536u && pair[0]==-10000 && pair[1]==5000);
        CeimGS_DocProtectFrame(&limiter,-60000,30000,pair);
        CHECK(pair[0]>=-32767 && pair[0]<-32760 && pair[1]==-pair[0]/2);
    }
    puts("DOC output: raw saturation, 16 levels and linked host overload protection passed");
    return 0;
}
