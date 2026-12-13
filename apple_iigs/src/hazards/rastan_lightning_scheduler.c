/*
 CeimGS - Lightning dispatch

 Coordinate lightning hazard updates and collision services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_lightning_scheduler.h"

static uint16_t adc16(uint16_t a, uint16_t b, uint16_t carryIn, uint16_t *carryOut)
{
    uint32_t sum = (uint32_t)a + (uint32_t)b + (uint32_t)(carryIn & 1u);
    if (carryOut != 0)
        *carryOut = (uint16_t)((sum >> 16) & 1u);
    return (uint16_t)sum;
}

RastanLightningProjection Rastan_LightningProjectBolt(
    uint16_t rawX,
    uint16_t rawY,
    RastanLightningReadWord24Fn readWord24,
    void *readUser)
{
    RastanLightningProjection p = {0};
    uint16_t shifted = (uint16_t)(rawX >> 4);
    uint16_t word = 0;

    p.tempX = rawX;
    p.tempY = rawY;

    /* $7E69 CMP #$00F3 / BCS $7EAA. */
    if (shifted >= 0x00F3u)
        return p;

    p.renderVisible = 1u;
    p.lookupIndex = (uint16_t)(rawX >> 5);

    /* Carry from the fifth LSR is original X bit 4. */
    if ((rawX & 0x0010u) == 0u)
    {
        p.lookupAddressLow16 = 0xE0B2u;
        if (readWord24 != 0)
            word = readWord24((uint32_t)(RAST_LIGHTNING_LOOKUP_B2 + p.lookupIndex), readUser);
        p.lookupWord = word;
        p.phaseY = (uint16_t)((word & 0x00F0u) << 1);
    }
    else
    {
        p.lookupAddressLow16 = 0xE0B1u;
        if (readWord24 != 0)
            word = readWord24((uint32_t)(RAST_LIGHTNING_LOOKUP_B1 + p.lookupIndex), readUser);
        p.lookupWord = word;
        p.phaseY = (uint16_t)((word & 0x0F00u) >> 3);
    }

    p.tempX = (uint16_t)(rawX + 0x0010u);
    p.tempY = (uint16_t)(rawY + (p.phaseY & 0x00E0u));
    p.renderTopSegment = (uint8_t)(p.phaseY < 0x0100u);
    return p;
}

static void write_palette(RastanLightningSchedulerContext *ctx,
                          RastanLightningPalette p)
{
    if (ctx->writeWord24 == 0)
        return;
    ctx->writeWord24(RAST_LIGHTNING_PALETTE_9E2A, p.word9E2A, ctx->writeUser);
    ctx->writeWord24(RAST_LIGHTNING_PALETTE_9E34, p.word9E34, ctx->writeUser);
    ctx->writeWord24(RAST_LIGHTNING_PALETTE_9E36, p.word9E36, ctx->writeUser);
}

static void draw_shape(RastanLightningSchedulerContext *ctx,
                       RastanDcbIndex dcb,
                       uint16_t shape,
                       uint16_t x,
                       uint16_t y)
{
    if (ctx->submitShape != 0)
        ctx->submitShape(dcb, shape, (int16_t)x, (int16_t)y, ctx->shapeUser);
}

static void render_bolt(RastanDcbIndex dcb,
                        const RastanDcbView *v,
                        RastanLightningSchedulerContext *ctx)
{
    RastanLightningProjection p =
        Rastan_LightningProjectBolt((uint16_t)v->x, (uint16_t)v->y,
                                         ctx->readWord24, ctx->readUser);
    uint16_t tempY;
    uint16_t y;
    uint16_t carry;

    if (!p.renderVisible)
        return;

    tempY = p.tempY;

    if (p.renderTopSegment)
    {
        /* $7ECC: the second ADC #$20 deliberately consumes carry from the first. */
        y = adc16(tempY, 0x0020u, 0u, &carry);
        tempY = adc16(y, 0x0020u, carry, 0);
        draw_shape(ctx, dcb, 0x1516u, p.tempX, y);
    }

    /* $7EE3: each coordinate expression starts with an explicit CLC/SEC. */
    y = (uint16_t)(tempY + 0x0020u);
    draw_shape(ctx, dcb, 0x1517u, p.tempX, y);

    y = (uint16_t)(tempY + 0x0040u);
    draw_shape(ctx, dcb, 0x1518u, (uint16_t)(p.tempX - 0x0020u), y);

    y = (uint16_t)(tempY + 0x0060u);
    draw_shape(ctx, dcb, 0x1519u, (uint16_t)(p.tempX - 0x0010u), y);
}

RastanLightningScheduledResult Rastan_LightningScheduledStep(
    RastanDcbIndex dcb,
    RastanLightningSchedulerContext *ctx)
{
    RastanDcbView v;
    uint16_t rng;
    int expired = 0;

    if (ctx == 0 || ctx->rng == 0)
        return RAST_LIGHTNING_SCHEDULED_UNSUPPORTED;

    v = Rastan_DcbRead(dcb);
    if (v.type != RAST_LIGHTNING_TYPE)
        return RAST_LIGHTNING_SCHEDULED_UNSUPPORTED;

    switch (v.action1)
    {
    case RAST_LIGHTNING_WAIT_SETUP:
        rng = ctx->rng(ctx->rngUser);
        v.step1 = Rastan_LightningWaitTicks(rng);
        v.action1 = RAST_LIGHTNING_WAITING;
        Rastan_DcbWrite(dcb, &v);
        return RAST_LIGHTNING_SCHEDULED_UPDATED;

    case RAST_LIGHTNING_WAITING:
        v.step1 = Rastan_LightningCountdown(v.step1, &expired);
        if (!expired)
        {
            Rastan_DcbWrite(dcb, &v);
            return RAST_LIGHTNING_SCHEDULED_WAITING;
        }
        v.action1 = RAST_LIGHTNING_EVENT;
        rng = ctx->rng(ctx->rngUser);
        {
            RastanLightningOrigin o =
                Rastan_LightningStrikeOrigin(ctx->cameraX, rng);
            v.x = o.x;
            v.y = o.y;
        }
        Rastan_DcbWrite(dcb, &v);
        /* Shipping $7E06 returns here; state $04 begins next dispatcher tick. */
        return RAST_LIGHTNING_SCHEDULED_STRIKE_ARMED;

    case RAST_LIGHTNING_EVENT:
        (void)Rastan_AudioSubmitSampled(
            ctx->audioServices, dcb,
            RAST_LIGHTNING_EVENT_A,
            RAST_LIGHTNING_EVENT_X,
            RAST_LIGHTNING_EVENT_Y);
        /* $7E2D falls through: $04 -> $06, then executes the flash body now. */
        v.action1 = (uint16_t)(v.action1 + 2u);
        write_palette(ctx, Rastan_LightningStrikePalette());
        render_bolt(dcb, &v, ctx);
        Rastan_DcbWrite(dcb, &v);
        return RAST_LIGHTNING_SCHEDULED_RENDERED;

    case RAST_LIGHTNING_FLASH:
        /* Entered $06 advances to $08 before drawing the second flash frame. */
        v.action1 = (uint16_t)(v.action1 + 2u);
        write_palette(ctx, Rastan_LightningStrikePalette());
        render_bolt(dcb, &v, ctx);
        Rastan_DcbWrite(dcb, &v);
        return RAST_LIGHTNING_SCHEDULED_RENDERED;

    case RAST_LIGHTNING_RESTORE:
        v.action1 = RAST_LIGHTNING_WAIT_SETUP;
        write_palette(ctx, Rastan_LightningRestorePalette());
        Rastan_DcbWrite(dcb, &v);
        return RAST_LIGHTNING_SCHEDULED_RESTORED;

    default:
        return RAST_LIGHTNING_SCHEDULED_UNSUPPORTED;
    }
}
