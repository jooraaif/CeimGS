/*
 CeimGS - Scanline audio sequencing

 Advance audio sequencing state through the native scanline service.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_scanline_audio.h"

#include <string.h>

#define A24(bank,off) ((((uint32_t)(bank)) << 16) | (uint32_t)(off))

static uint16_t r16(const RastanScanlineHooks *h, uint32_t a)
{
    uint16_t lo = h->read8(a, h->user);
    uint16_t hi = h->read8((a & UINT32_C(0xFF0000)) | ((a + 1u) & UINT32_C(0xFFFF)), h->user);
    return (uint16_t)(lo | (hi << 8));
}

static void w16(const RastanScanlineHooks *h, uint32_t a, uint16_t v)
{
    h->write8(a, (uint8_t)v, h->user);
    h->write8((a & UINT32_C(0xFF0000)) | ((a + 1u) & UINT32_C(0xFFFF)), (uint8_t)(v >> 8), h->user);
}
/* The sequence pointer wraps within its current 64 KiB bank, not
 * into the next bank of a linear host address space. */
static uint32_t seqaddr(const RastanScanlineState *s, uint16_t add)
{
    return A24((uint8_t)s->state74,(uint16_t)(s->ptr72+add));
}

static void clear_irq(const RastanScanlineHooks *h, uint16_t a)
{
    w16(h, A24(0xE0u,0xC032u), a);
}

int Rastan_AudioRamp0C37(const RastanScanlineHooks *h)
{
    int x;
    if (!h || !h->read8 || !h->write8)
        return 0;
    /* Seven music channels use pairs of oscillators. Each channel's
     * release accumulator supplies the same high-byte volume to both
     * members; carry determines when the release reaches zero. */
    for (x = 12; x >= 0; x -= 2)
    {
        uint16_t delta = r16(h, A24(0x03u,(uint16_t)(0x0F0Du+x)));
        uint16_t acc;
        uint32_t sum;
        uint16_t out;
        uint8_t vol;
        if (delta == 0u)
            continue;
        acc = r16(h, A24(0x03u,(uint16_t)(0x0EFFu+x)));
        sum = (uint32_t)delta + (uint32_t)acc;
        if (sum > 0xFFFFu)
        {
            out = (uint16_t)sum;
            w16(h, A24(0x03u,(uint16_t)(0x0EFFu+x)), out);
        }
        else
        {
            out = 0u;
            w16(h, A24(0x03u,(uint16_t)(0x0F0Du+x)), 0u);
            w16(h, A24(0x03u,(uint16_t)(0x0EFFu+x)), 0u);
        }
        vol = (uint8_t)(out >> 8);
        h->write8(A24(0xE1u,0xC03Eu), (uint8_t)(0x40u | (uint8_t)x), h->user);
        h->write8(A24(0xE1u,0xC03Du), vol, h->user);
        h->write8(A24(0xE1u,0xC03Eu), (uint8_t)(0x41u | (uint8_t)x), h->user);
        h->write8(A24(0xE1u,0xC03Du), vol, h->user);
    }
    return 1;
}

int Rastan_ScanlineAudioStep0AB0(RastanScanlineState *s,
                                      const RastanScanlineHooks *h,
                                      RastanScanlineStepResult *result)
{
    RastanScanlineStepResult r;
    uint16_t a, word0;
    memset(&r, 0, sizeof(r));
    if (result)
        memset(result, 0, sizeof(*result));
    if (!s || !h || !h->read8 || !h->write8 || !h->command0C6C)
        return 0;

    /* The original interrupt cadence is part of the music timing.
     * One visit out of six acknowledges the interrupt without advancing
     * the ramp or event countdown. This is not a game-frame clock. */
    s->cadenceBE = (int16_t)(s->cadenceBE - 1);
    if (s->cadenceBE < 0)
    {
        s->cadenceBE = 5;
        a = 5u;
        r.result = RAST_SCANLINE_SKIP_CADENCE;
        r.clearWord = a;
        clear_irq(h, a);
        if (result)
            * result = r;
        return 1;
    }

    if (h->latch0D93)
        h->latch0D93(h->user);
    if (!Rastan_AudioRamp0C37(h))
        return 0;

    a = (uint16_t)s->state74;
    if (s->state74 < 0)
    {
        r.result = RAST_SCANLINE_INACTIVE;
        r.clearWord = a;
        clear_irq(h, a);
        if (result)
            * result = r;
        return 1;
    }

    s->countdown76 = (uint16_t)(s->countdown76 - 1u);
    if (s->countdown76 != 0u)
    {
        r.result = RAST_SCANLINE_COUNTDOWN;
        r.clearWord = a;
        clear_irq(h, a);
        if (result)
            * result = r;
        return 1;
    }

    for (;;)
    {
        a = h->command0C6C(s, h->user);
        ++r.commandCalls;
        s->ptr72 = (uint16_t)(s->ptr72 + (a & 0x00FFu));
        word0 = r16(h, seqaddr(s, 0u));
        s->ptr72 = (uint16_t)(s->ptr72 + 1u);
        a = (uint16_t)(word0 & 0x00FFu);
        /* A zero duration chains another command in the same visit.
         * Ordinary durations delay the next command; $80 introduces
         * either an extended duration or a stream restart/stop record. */
        if (a == 0u)
            continue;
        if (a != 0x0080u)
        {
            s->countdown76 = a;
            r.result = RAST_SCANLINE_STREAM_DURATION;
            r.clearWord = a;
            clear_irq(h, a);
            if (result)
                * result = r;
            return 1;
        }

        word0 = r16(h, seqaddr(s, 0u));
        if (word0 == 0u)
        {
            s->ptr72 = r16(h, A24(0x03u,0x0EFBu));
            s->state74 = (int16_t)r16(h, A24(0x03u,0x0EFDu));
            a = (uint16_t)s->state74;
            if (s->state74 < 0)
            {
                r.result = RAST_SCANLINE_STREAM_STOP;
                r.clearWord = a;
                clear_irq(h, a);
                if (result)
                    * result = r;
                return 1;
            }
            a = (uint16_t)((r16(h, seqaddr(s, 0u)) & 0x00FFu) + 1u);
            s->countdown76 = a;
            s->ptr72 = (uint16_t)(s->ptr72 + 1u);
            r.result = RAST_SCANLINE_STREAM_RESTART;
            r.clearWord = a;
            clear_irq(h, a);
            if (result)
                * result = r;
            return 1;
        }

        a = (uint16_t)((r16(h, seqaddr(s, 2u)) & 0x00FFu) + word0);
        s->ptr72 = (uint16_t)(s->ptr72 + 3u);
        s->countdown76 = a;
        r.result = RAST_SCANLINE_STREAM_DURATION;
        r.clearWord = a;
        clear_irq(h, a);
        if (result)
            * result = r;
        return 1;
    }
}
