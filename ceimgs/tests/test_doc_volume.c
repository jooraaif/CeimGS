/*
 CeimGS - DOC volume regression tests

 Verify signed gain response and accumulator bounds.
 See LEGAL.md for copyright and licensing information.
*/

#include "doc_volume.h"
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    unsigned v;
    CHECK(CeimGS_DocVolumeQ8(0) == 0);
    CHECK(CeimGS_DocVolumeQ8(1) == -274);
    CHECK(CeimGS_DocVolumeQ8(8) == -272);
    CHECK(CeimGS_DocVolumeQ8(16) == -233);
    CHECK(CeimGS_DocVolumeQ8(22) == 45);
    CHECK(CeimGS_DocVolumeQ8(32) == 1749);
    CHECK(CeimGS_DocVolumeQ8(64) == 9592);
    CHECK(CeimGS_DocVolumeQ8(128) == 27188);
    CHECK(CeimGS_DocVolumeQ8(192) == 46004);
    CHECK(CeimGS_DocVolumeQ8(255) == 65280);
    for (v = 1; v < 256; ++v) {
        int32_t g = CeimGS_DocVolumeQ8((uint8_t)v);
        CHECK(g >= -275 && g <= 65280);
        if (v > 1) CHECK(g >= CeimGS_DocVolumeQ8((uint8_t)(v - 1)));
    }
    /* Worst-case 32 oscillators fit a signed 32-bit accumulator. */
    CHECK(32 * 127 * CeimGS_DocVolumeQ8(255) == 265297920);
    CHECK(32 * -127 * CeimGS_DocVolumeQ8(255) == -265297920);
    puts("DOC signed Q8 response: all 256 entries and accumulator range passed");
    return 0;
}
