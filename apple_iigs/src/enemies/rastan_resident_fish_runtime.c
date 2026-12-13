/*
 CeimGS - Resident fish runtime

 Native fish movement and animation state updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_resident_fish_runtime.h"

static uint16_t u16_add(uint16_t a, uint16_t b)
{
    return (uint16_t)(a + b);
}

static uint16_t u16_sub(uint16_t a, uint16_t b)
{
    return (uint16_t)(a - b);
}

/* Native adjacent ADC/SBC instructions retain carry/borrow.  The
 * intermediate word wraps before the next instruction consumes carry. */
static uint16_t fish_adc16(uint16_t a, uint16_t b, uint16_t *carry)
{
    const uint32_t sum = (uint32_t)a + b + *carry;
    *carry = (uint16_t)(sum >> 16);
    return (uint16_t)sum;
}

static uint16_t fish_sbc16(uint16_t a, uint16_t b, uint16_t *carry)
{
    const uint32_t sub = (uint32_t)b + (1u - *carry);
    *carry = (uint16_t)((uint32_t)a >= sub);
    return (uint16_t)((uint32_t)a - sub);
}

/* $7411/$7553 and $7450/$748F/$7596/$75D6. */
static uint16_t fish_sub_chain(uint16_t y, uint16_t extent,
                               uint16_t delta, bool repeat)
{
    uint16_t carry = 1u;
    y = fish_sbc16(y, extent, &carry);
    y = fish_sbc16(y, delta, &carry);
    if (repeat)
        y = fish_sbc16(y, delta, &carry);
    return y;
}

static uint16_t fish_add_chain(uint16_t a, uint16_t b, uint16_t c)
{
    uint16_t carry = 0u;
    a = fish_adc16(a, b, &carry);
    return fish_adc16(a, c, &carry);
}

/* For paths without a following CLC, preserve the shape ADC's carry. */
static uint16_t fish_shape_with_carry(uint16_t base, uint16_t phase,
                                     uint16_t *carry)
{
    *carry = 0u;
    return fish_adc16(phase, base, carry);
}

static uint16_t fish_shape_outbound(uint16_t base, uint16_t phase)
{
    return u16_add((uint16_t)(0x8000u + phase), base);
}

static void advance_state_by_two(RastanDcbView *fish)
{
    fish->action1 = u16_add(fish->action1, 2u);
}

static bool fish_delay_tick(RastanDcbView *fish)
{
    /*
     * $73C4: DEC STEP2; BPL exits while bit 15 remains clear.
     * Transition occurs only on the update that wraps 0 -> $FFFF.
     */
    fish->step2 = (uint16_t)(fish->step2 - 1u);
    if ((fish->step2 & 0x8000u) == 0u)
        return true;

    advance_state_by_two(fish);
    fish->step1 = 0;
    return true;
}

RastanDcbIndex Rastan_FishConstruct(
    int16_t anchorX,
    int16_t anchorY,
    uint16_t travelExtent,
    uint16_t rngWord)
{
    RastanDcbIndex dcb = Rastan_DcbAlloc(
        RAST_FISH_TYPE, anchorX, anchorY);
    RastanDcbView v = Rastan_DcbRead(dcb);
    const uint16_t delay = (uint16_t)((rngWord & 0x001Fu) + 1u);

    v.shapeSet = RAST_FISH_SHAPE_SET;
    v.xtra2 = RAST_FISH_SHAPE_BASE;
    v.xtra3 = delay;
    v.xtra4 = travelExtent;
    v.step2 = delay;

    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

RastanFishUpdateResult Rastan_FishAdvance(
    RastanDcbView *fish,
    RastanFishPose *pose)
{
    uint16_t s = fish->step1;
    uint16_t ax = (uint16_t)fish->x;
    uint16_t ay = (uint16_t)fish->y;
    uint16_t extent = fish->xtra4;
    uint16_t carry;

    switch (fish->action1)
    {
    case 0x00u:
    case 0x0Cu:
        fish_delay_tick(fish);
        return RAST_FISH_UPDATE_DELAY;

    case 0x02u: /* $73D6 */
        pose->y = (int16_t)u16_sub(ay, s);
        pose->x = (int16_t)ax;
        pose->shape = fish_shape_outbound(fish->xtra2, 0u);
        s = u16_add(s, 12u);
        if (s >= extent)
        {
            advance_state_by_two(fish);
            s = 0;
        }
        break;

    case 0x04u: /* $740C */
        pose->y = (int16_t)fish_sub_chain(ay, extent, s, true);
        pose->x = (int16_t)u16_add(ax, s);
        pose->shape = fish_shape_with_carry(fish->xtra2, 0x8001u, &carry);
        s = fish_adc16(s, 4u, &carry);
        if (s >= 16u)
        {
            advance_state_by_two(fish);
            s = 0;
        }
        break;

    case 0x06u: /* $744B */
        pose->y = (int16_t)fish_sub_chain(ay, extent, 32u, false);
        pose->x = (int16_t)fish_add_chain(ax, 16u, s);
        pose->shape = fish_shape_with_carry(fish->xtra2, 0x8002u, &carry);
        s = fish_adc16(s, 6u, &carry);
        if (s >= 32u)
        {
            advance_state_by_two(fish);
            s = 0;
        }
        break;

    case 0x08u: /* $748A */
        pose->y = (int16_t)fish_add_chain(
            fish_sub_chain(ay, extent, 32u, false), s, s);
        pose->x = (int16_t)fish_add_chain(ax, 48u, s);
        pose->shape = fish_shape_with_carry(fish->xtra2, 0x8003u, &carry);
        s = fish_adc16(s, 4u, &carry);
        if (s >= 16u)
        {
            advance_state_by_two(fish);
            s = 0;
        }
        break;

    case 0x0Au: /* $74D0 */
        pose->y = (int16_t)u16_add(u16_sub(ay, extent), s);
        pose->x = (int16_t)u16_add(ax, 64u);
        pose->shape = fish_shape_outbound(fish->xtra2, 4u);
        s = u16_add(s, 12u);
        if (s >= extent)
        {
            advance_state_by_two(fish); /* -> $0C delay */
            fish->step2 = fish->xtra3;
            s = 0;
        }
        break;

    case 0x0Eu: /* $7514 */
        pose->y = (int16_t)u16_sub(ay, s);
        pose->x = (int16_t)u16_add(ax, 64u);
        pose->shape = u16_add(fish->xtra2, 4u);
        s = u16_add(s, 12u);
        if (s >= extent)
        {
            advance_state_by_two(fish);
            s = 0;
        }
        break;

    case 0x10u: /* $754E */
        pose->y = (int16_t)fish_sub_chain(ay, extent, s, true);
        pose->x = (int16_t)u16_sub(u16_add(ax, 64u), s);
        pose->shape = fish_shape_with_carry(fish->xtra2, 3u, &carry);
        s = fish_adc16(s, 4u, &carry);
        if (s >= 16u)
        {
            advance_state_by_two(fish);
            s = 0;
        }
        break;

    case 0x12u: /* $7591 */
        pose->y = (int16_t)fish_sub_chain(ay, extent, 32u, false);
        pose->x = (int16_t)u16_sub(u16_add(ax, 48u), s);
        pose->shape = fish_shape_with_carry(fish->xtra2, 2u, &carry);
        s = fish_adc16(s, 6u, &carry);
        if (s >= 32u)
        {
            advance_state_by_two(fish);
            s = 0;
        }
        break;

    case 0x14u: /* $75D1 */
        pose->y = (int16_t)fish_add_chain(
            fish_sub_chain(ay, extent, 32u, false), s, s);
        carry = 1u;
        pose->x = (int16_t)fish_sbc16(u16_add(ax, 16u), s, &carry);
        pose->shape = u16_add(fish->xtra2, 1u);
        /*
         * $75FE inherits carry from SEC/SBC STEP1 at $75ED.
         * INC A used for the shape does not alter carry.  Normal range
         * therefore advances by 5; a borrowed X calculation advances by 4.
         */
        s = fish_adc16(s, 4u, &carry);
        if (s >= 16u)
        {
            advance_state_by_two(fish);
            s = 0;
        }
        break;

    case 0x16u: /* $7615 */
        pose->y = (int16_t)u16_add(u16_sub(ay, extent), s);
        pose->x = (int16_t)ax;
        pose->shape = fish->xtra2;
        s = u16_add(s, 12u);
        if (s >= extent)
        {
            fish->action1 = 0;
            fish->step2 = fish->xtra3;
            s = 0;
        }
        break;

    default:
        /* The shipping dispatcher table only defines the twelve even states. */
        return RAST_FISH_UPDATE_DELAY;
    }

    fish->step1 = s;
    return RAST_FISH_UPDATE_POSE;
}

RastanFishHitOutcome Rastan_FishClassifyHit(uint16_t collisionReturn)
{
    return ((collisionReturn & 0x00FFu) != 0u)
        ? RAST_FISH_HIT_CONVERT_TO_IMPACT
        : RAST_FISH_HIT_NONE;
}

uint16_t Rastan_FishKillScoreUnits(void)
{
    return RAST_FISH_SCORE_UNITS;
}
