/*
 CeimGS - Original player rendering

 Reconstruct player pose selection and native drawing operations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_retail_render.h"

#include <stddef.h>

static const uint16_t kRenderHandlers[17] = {
    0x95B1u, 0x95C6u, 0x95E4u, 0x9602u, 0x9668u, 0x966Eu,
    0x9668u, 0x966Eu, 0x9668u, 0x9683u, 0x972Du, 0x97D3u,
    0x96A9u, 0x9879u, 0x9879u, 0x966Eu, 0x9668u
};

static uint16_t Add16(uint16_t a, int16_t b)
{
    return (uint16_t)(a + (uint16_t)b);
}

static uint16_t ShapeFace(uint16_t shape, uint16_t face)
{
    return (uint16_t)(shape | face);
}

static RastanPlayerRetailRenderResult Empty(const RastanPlayerRetailRenderInput *in)
{
    RastanPlayerRetailRenderResult r = {0};
    r.disposition = RASTAN_PLAYER_RENDER_UNSUPPORTED;
    if (in)
    {
        r.step1 = in->step1;
        r.step2 = in->step2;
    }
    return r;
}

static void Push(RastanPlayerRetailRenderResult *r,
                 uint16_t shape, uint16_t face, uint16_t x, uint16_t y)
{
    if (r->drawCount >= 3u)
        return;
    r->draws[r->drawCount].shapeWord = ShapeFace(shape, face);
    r->draws[r->drawCount].x = x;
    r->draws[r->drawCount].y = y;
    ++r->drawCount;
}

bool Rastan_PlayerRenderHandlerForAction(uint16_t action1,
                                               uint32_t *outAddress)
{
    uint16_t index;
    if ((action1 & 1u) != 0u || action1 > 0x20u)
        return false;
    index = (uint16_t)(action1 >> 1);
    if (outAddress)
        *outAddress = 0x020000u | kRenderHandlers[index];
    return true;
}

static RastanPlayerRetailRenderResult Render12(
    const RastanPlayerRetailRenderInput *in)
{
    RastanPlayerRetailRenderResult r = Empty(in);
    uint16_t drawY = in->posY;
    r.disposition = RASTAN_PLAYER_RENDER_LOCAL;
    r.handlerAddress = RASTAN_PLAYER_RENDER_12_ADDR;

    /* Shipping temporarily stores Y+3 only for negative FACE before helpers. */
    if ((in->face & 0x8000u) != 0u)
    {
        drawY = Add16(drawY, 3);
        r.temporarilyAdjustPlayerY = true;
        r.temporaryPlayerY = drawY;
    }
    Push(&r, 0x002Au, in->face, in->posX, drawY);
    r.requestHelper99E6 = true;
    r.requestHelper8221 = true;
    return r;
}

static RastanPlayerRetailRenderResult Render18(
    const RastanPlayerRetailRenderInput *in)
{
    static const uint16_t mainShape[8] = {
        0x2Eu,0x2Fu,0x30u,0x31u,0x32u,0x33u,0x34u,0x35u
    };
    static const uint16_t middleShape[8] = {
        0x2Bu,0x2Cu,0x2Cu,0x2Cu,0xFFFFu,0xFFFFu,0xFFFFu,0xFFFFu
    };
    static const uint16_t upperShape[8] = {
        0xFFFFu,0x2Du,0x2Du,0x2Du,0x2Du,0xFFFFu,0xFFFFu,0xFFFFu
    };
    RastanPlayerRetailRenderResult r = Empty(in);
    r.disposition = RASTAN_PLAYER_RENDER_LOCAL;
    r.handlerAddress = RASTAN_PLAYER_RENDER_18_ADDR;

    if (in->step1 < 0x0010u)
    {
        const uint16_t phase = (uint16_t)((in->step1 & 0x000Eu) >> 1);
        Push(&r, mainShape[phase], in->face, in->posX, in->posY);
        if (middleShape[phase] != 0xFFFFu)
            Push(&r, middleShape[phase], in->face, in->posX, in->posY);
        if (upperShape[phase] != 0xFFFFu)
            Push(&r, upperShape[phase], in->face, in->posX,
                 Add16(in->posY, -15));
    }
    r.step1 = (uint16_t)(in->step1 + 1u);
    return r;
}

static RastanPlayerRetailRenderResult Render14or16(
    const RastanPlayerRetailRenderInput *in,
    bool state16)
{
    static const uint16_t main14[7] = {0x36u, 0x37u, 0x38u, 0x39u, 0x3Au, 0x3Bu, 0x3Cu};
    static const uint16_t mid14[7]  = {0x2Cu, 0x2Cu, 0x2Cu, 0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu};
    static const uint16_t top14[7]  = {0x2Du, 0x2Du, 0x2Du, 0x2Du, 0x2Du, 0xFFFFu, 0xFFFFu};
    static const int16_t off14[7]   = {0, 8, 15, 22, 29, 0, 0};

    static const uint16_t main16[7] = {0x3Du, 0x3Eu, 0x3Fu, 0x40u, 0x41u, 0x42u, 0x43u};
    static const uint16_t mid16[7]  = {0x2Cu, 0x2Cu, 0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu};
    static const uint16_t top16[7]  = {0x2Du, 0x2Du, 0x2Du, 0x2Du, 0xFFFFu, 0xFFFFu, 0xFFFFu};
    static const int16_t off16[7]   = {3, 11, 17, 23, 30, 0, 0};

    const uint16_t *mainShape = state16 ? main16 : main14;
    const uint16_t *middleShape = state16 ? mid16 : mid14;
    const uint16_t *upperShape = state16 ? top16 : top14;
    const int16_t *offset = state16 ? off16 : off14;
    const int16_t baseY = state16 ? 8 : 12;
    const int16_t upperBaseY = state16 ? -7 : -3;
    RastanPlayerRetailRenderResult r = Empty(in);

    r.disposition = RASTAN_PLAYER_RENDER_LOCAL;
    r.handlerAddress = state16 ? RASTAN_PLAYER_RENDER_16_ADDR
                               : RASTAN_PLAYER_RENDER_14_ADDR;
    if (in->step1 < 0x000Eu)
    {
        const uint16_t phase = (uint16_t)((in->step1 & 0x000Eu) >> 1);
        Push(&r, mainShape[phase], in->face, in->posX,
             Add16(in->posY, baseY));
        if (middleShape[phase] != 0xFFFFu)
            Push(&r, middleShape[phase], in->face, in->posX,
                 Add16(in->posY, (int16_t)(baseY + offset[phase])));
        if (upperShape[phase] != 0xFFFFu)
            Push(&r, upperShape[phase], in->face, in->posX,
                 Add16(in->posY, (int16_t)(upperBaseY + offset[phase])));
    }
    r.step1 = (uint16_t)(in->step1 + 1u);
    return r;
}

static RastanPlayerRetailRenderResult Render1A1C(
    const RastanPlayerRetailRenderInput *in)
{
    static const uint16_t baseA[4] = {0x26u, 0x27u, 0x28u, 0x26u};
    static const uint16_t baseB[4] = {0x22u, 0x23u, 0x24u, 0x25u};
    static const uint16_t attackOffset[7] = {4u, 8u, 10u, 10u, 10u, 6u, 2u};
    static const uint16_t attackAByOffset[6] = {0u, 1u, 2u, 3u, 4u, 5u};
    static const uint16_t attackBByOffset[6] = {0u, 0x15u, 0x15u, 0x16u, 0x17u, 0x18u};
    RastanPlayerRetailRenderResult r = Empty(in);
    const uint16_t facingXAdjust = ((in->face & 0x8000u) == 0u) ? 1u : 0u;

    r.disposition = RASTAN_PLAYER_RENDER_LOCAL;
    r.handlerAddress = RASTAN_PLAYER_RENDER_1A1C_ADDR;

    /* $9879-$9896 always draws the hanging legs BEFORE testing Action2.
     * Attack replaces only the upper pieces; it must retain this first draw. */
    {
        const uint16_t phase = (uint16_t)((in->step1 & 0x0006u) >> 1);
        Push(&r, baseA[phase], in->face,
             (uint16_t)(in->posX + facingXAdjust), in->posY);
    }
    if (in->action2 == 0u)
    {
        const uint16_t phase = (uint16_t)((in->step1 & 0x0006u) >> 1);
        Push(&r, baseB[phase], in->face,
             (uint16_t)(in->posX + facingXAdjust), in->posY);
        return r;
    }

    /* Shipping attack overlay assumes STEP2 is even and in 0..12. */
    if ((in->step2 & 1u) != 0u || in->step2 > 12u)
    {
        r.disposition = RASTAN_PLAYER_RENDER_UNSUPPORTED;
        return r;
    }
    {
        const uint16_t phase = (uint16_t)(in->step2 >> 1);
        const uint16_t off = attackOffset[phase];
        const uint16_t wordIndex = (uint16_t)(off >> 1);
        uint16_t tempX;

        /* LDA #3 / BIT FACE / CLC / [EOR;SEC] / ADC POSX => +/-3. */
        tempX = ((in->face & 0x8000u) == 0u)
              ? (uint16_t)(in->posX + 3u)
              : (uint16_t)(in->posX - 3u);
        r.temporarilyAdjustPlayerX = true;
        r.temporaryPlayerX = tempX;
        r.step2 = (uint16_t)(in->step2 + 2u);

        Push(&r, attackAByOffset[wordIndex], in->face,
             (uint16_t)(tempX + facingXAdjust), in->posY);
        Push(&r, attackBByOffset[wordIndex], in->face,
             (uint16_t)(tempX + facingXAdjust), Add16(in->posY, -15));
        r.requestHelper8221 = true;
    }
    return r;
}

RastanPlayerRetailRenderResult Rastan_PlayerRetailRenderPlan(
    const RastanPlayerRetailRenderInput *input)
{
    RastanPlayerRetailRenderResult r;
    uint32_t handler = 0u;
    if (!input)
        return Empty(input);
    if (!Rastan_PlayerRenderHandlerForAction(input->action1, &handler))
        return Empty(input);

    switch (input->action1)
    {
        case RASTAN_PLAYER_RAW_12:
            return Render12(input);
        case RASTAN_PLAYER_RAW_14:
            return Render14or16(input, false);
        case RASTAN_PLAYER_RAW_16:
            return Render14or16(input, true);
        case RASTAN_PLAYER_RAW_18:
            return Render18(input);
        case RASTAN_PLAYER_RAW_1A:
        case RASTAN_PLAYER_RAW_1C:
            return Render1A1C(input);
        case RASTAN_PLAYER_RAW_1E:
        case RASTAN_PLAYER_RAW_20:
            r = Empty(input);
            r.disposition = RASTAN_PLAYER_RENDER_DELEGATE_COMMON;
            r.handlerAddress = handler;
            r.delegatedHandlerAddress = handler;
            return r;
        default:
            return Empty(input);
    }
}

