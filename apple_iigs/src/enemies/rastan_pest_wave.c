/*
 CeimGS - Flying pest waves

 Reconstruct the native wave admission and spawning rules.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_pest_wave.h"

const uint16_t g_rastanPestWaveOffsetX[RASTAN_PEST_WAVE_COUNT] = {
    0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0040u,
    0x0040u, 0x0080u, 0x0080u, 0x0080u, 0x0080u
};

const uint16_t g_rastanPestWaveOffsetY[RASTAN_PEST_WAVE_COUNT] = {
    0x0000u, 0x0035u, 0x006Au, 0x00A0u, 0x0000u,
    0x00A0u, 0x0000u, 0x0035u, 0x006Au, 0x00A0u
};

static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

RastanPestWaveResult Rastan_PestWaveTrigger(
    uint16_t viewX,
    uint16_t viewY,
    RastanPestWaveScratch *scratch)
{
    RastanPestWaveResult result = {0u, 0u, 0u, false};
    uint16_t highWater = Rastan_DcbHighWaterCount();
    uint16_t slot;
    int i;

    /*
     * $C26F..$C28F: descending scan over the current high-water range.
     * Only already-normalized type-$5E / selector-$18 objects are removed.
     * The raw $6C counter is decremented exactly once per removal.
     */
    for (slot = highWater; slot != 0u; --slot)
    {
        RastanDcbIndex dcb = (RastanDcbIndex)((slot - 1u) << 1);
        RastanDcbView v = Rastan_DcbRead(dcb);

        if (v.type == RASTAN_PEST_WAVE_TYPE &&
            v.xtra3 == RASTAN_PEST_WAVE_EXISTING_VARIANT) {
            Rastan_DcbFree(dcb);
            Rastan_DcbRawCounter6CDecrement();
            result.removedExisting =
                (uint16_t)(result.removedExisting + 1u);
        }
    }

    /*
     * $C290..$C2AD indexes the two ten-word tables from X=$12 down to zero,
     * so the released spawn order is table entries 9,8,...,0.
     */
    for (i = RASTAN_PEST_WAVE_COUNT - 1; i >= 0; --i)
    {
        uint16_t x = (uint16_t)(viewX + g_rastanPestWaveOffsetX[i]);
        uint16_t y = (uint16_t)(viewY + g_rastanPestWaveOffsetY[i]);
        RastanDcbIndex dcb;
        RastanDcbView v;

        if (scratch != NULL)
        {
            scratch->rawC5F3 = 0x0000u;
            scratch->rawC5F1 = RASTAN_PEST_WAVE_RAW_SELECTOR;
            scratch->rawC5F5 = 0xFFFFu;
            scratch->rawC5EF = y;
            scratch->rawC5ED = x;
        }

        result.spawnAttempts = (uint16_t)(result.spawnAttempts + 1u);

        /* $C30E: A=$005E, X=spawnX, Y=spawnY -> JSR $3807. */
        dcb = Rastan_DcbAlloc(
            RASTAN_PEST_WAVE_TYPE, (int16_t)x, (int16_t)y);
        if (dcb == RASTAN_DCB_INVALID_INDEX)
        {
            /* Host-only safety boundary inherited from the $3807 facade. */
            result.hostAllocatorSaturated = true;
            continue;
        }

        /*
         * $C314..$C32B: constructor post-allocation lanes.
         * xtra1/xtra2 begin at the spawn coordinate; xtra3 is raw $1A;
         * STEP2/link is zero. The existing $5E scheduler owns later motion.
         */
        v = Rastan_DcbRead(dcb);
        v.xtra1 = x;
        v.xtra2 = y;
        v.xtra3 = RASTAN_PEST_WAVE_RAW_SELECTOR;
        v.step2 = 0x0000u;
        Rastan_DcbWrite(dcb, &v);

        result.spawned = (uint16_t)(result.spawned + 1u);
    }

    return result;
}

bool Rastan_PestWaveIntegrityProbe(
    const uint8_t *bank03,
    size_t bank03Size,
    uint16_t *folded,
    uint16_t *sentinel)
{
    uint16_t a = 0u;
    uint16_t x = 0u;
    uint16_t y = RASTAN_PEST_WAVE_INTEGRITY_WORDS;
    size_t required = (size_t)RASTAN_PEST_WAVE_INTEGRITY_SENTINEL + 2u;
    uint16_t compareWord;

    if (bank03 == NULL || bank03Size < required)
        return false;

    /*
     * $C381..$C397, reached only by the first raw-$1A pest while $C5F5=$FFFF:
     *
     *   A=0, X=0, Y=$0232
     * loop:
     *   ASL A
     *   ADC $03:C867,X
     *   INX / INX
     *   DEY / BNE
     *   SEC
     *   SBC $03:C867,X
     *   BEQ clean
     *
     * ASL supplies the Carry consumed by each ADC; ADC's Carry is overwritten
     * by the following ASL and therefore does not feed the next iteration.
     */
    while (y != 0u)
    {
        uint16_t carry = (uint16_t)(a >> 15);
        uint16_t word = read_le16(
            bank03 + RASTAN_PEST_WAVE_INTEGRITY_START + x);
        a = (uint16_t)(a << 1);
        a = (uint16_t)(a + word + carry);
        x = (uint16_t)(x + 2u);
        y = (uint16_t)(y - 1u);
    }

    compareWord = read_le16(
        bank03 + RASTAN_PEST_WAVE_INTEGRITY_START + x);

    if (folded != NULL)
        *folded = a;
    if (sentinel != NULL)
        *sentinel = compareWord;

    return a == compareWord;
}
