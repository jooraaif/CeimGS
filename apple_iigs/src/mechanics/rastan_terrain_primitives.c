/*
 CeimGS - Terrain probe primitives

 Reconstruct low-level terrain reads, support and clearance probes.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_terrain_primitives.h"

#include <stdbool.h>

enum
{
    RAST_TERRAIN_ROW_TABLE_BASE = 0xE1A000u,
    RAST_TERRAIN_WORD_BASE      = 0x063000u
};

static uint16_t read_word(
    const RastanTerrainMemory *memory,
    uint32_t address)
{
    if (memory == 0 || memory->readWord24 == 0)
        return 0;
    return memory->readWord24(address & 0x00FFFFFFu, memory->user);
}

static uint16_t adc16(uint16_t a, uint16_t b, bool *carry)
{
    uint32_t sum =
        (uint32_t)a + (uint32_t)b + (*carry ? 1u : 0u);
    *carry = sum > 0xFFFFu;
    return (uint16_t)sum;
}

static uint16_t asl16(uint16_t a, bool *carry)
{
    *carry = (a & 0x8000u) != 0u;
    return (uint16_t)(a << 1);
}

static uint16_t lsr16(uint16_t a, bool *carry)
{
    *carry = (a & 1u) != 0u;
    return (uint16_t)(a >> 1);
}

static void cmp16(uint16_t a, uint16_t b, bool *carry)
{
    *carry = a >= b;
}

static uint16_t shifted_origin(uint16_t base, int16_t shift)
{
    return (uint16_t)(base + (uint16_t)shift);
}

RastanTerrain368CResult Rastan_TerrainPrimitive368C(
    const RastanTerrainProbeSetup *setup,
    int16_t xShift,
    int16_t yShift,
    const RastanTerrainMemory *memory)
{
    RastanTerrain368CResult out = {0, false};
    uint16_t a;
    uint16_t x;
    uint16_t dp0C;
    uint16_t dp10;
    uint16_t dp12;
    uint16_t anchorX;
    uint16_t anchorY;
    bool carry;

    if (setup == 0)
        return out;

    anchorX = shifted_origin((uint16_t)setup->anchorX, xShift);
    anchorY = shifted_origin((uint16_t)setup->anchorY, yShift);

    /*
     * $368C:
     *   LDA $52 / STA $0E
     *   SEC
     *   INC A
     *   ADC $4C
     *   ASL
     *   TAX
     */
    a = (uint16_t)setup->raw52;
    carry = true;
    a = (uint16_t)(a + 1u);       /* INC A: carry unchanged */
    a = adc16(a, anchorY, &carry);
    a = asl16(a, &carry);
    x = a;

    /*
     *   LDA $4A
     *   ADC $54                   ; consumes carry from ASL above
     *   STA $12
     */
    a = anchorX;
    a = adc16(a, (uint16_t)setup->raw54, &carry);
    dp12 = a;

    /*
     *   AND #$FFF0
     *   LSR / LSR / LSR
     *
     * Masking the low nibble guarantees carry is clear after the third LSR.
     */
    a &= 0xFFF0u;
    a = lsr16(a, &carry);
    a = lsr16(a, &carry);
    a = lsr16(a, &carry);
    dp10 = a;

    /* ADC $E1A000,X / TAX / LDA $063000,X */
    a = adc16(
        a,
        read_word(memory, RAST_TERRAIN_ROW_TABLE_BASE + x),
        &carry);
    x = a;
    a = read_word(memory, RAST_TERRAIN_WORD_BASE + x);
    dp0C = a;

    /*
     * $36AF BIT #$2000 / $36B2 BEQ $36C3:
     * bit $2000 controls only the half-cell adjustment, not the
     * first-word solidity test. Both paths reach CMP #$8000.
     */
    if ((a & 0x2000u) != 0u)
    {
        uint16_t low = (uint16_t)(dp12 & 0x000Fu);
        cmp16(low, 8u, &carry);

        a = dp0C;
        if (carry)
            a |= 0x8000u;

    }

    /* $36C3 CMP #$8000 / BCC $36C9 / RTS.
     * T.14b: the old C incorrectly nested this return under bit $2000,
     * so a solid first tile followed by an empty tile could cause an
     * early leap/fall. Preserve A and carry, without reading sample two. */
    cmp16(a, 0x8000u, &carry);
    if (carry)
    {
        out.word = a;
        out.carrySet = true;
        return out;
    }

    /*
     * Second horizontal sample: $36C9 LDA $4A / ADC $56.
     * Reaching this path always consumes clear carry from CMP #$8000.
     */
    a = anchorX;
    a = adc16(a, (uint16_t)setup->raw56, &carry);
    dp12 = a;

    a &= 0xFFF0u;
    a = lsr16(a, &carry);
    a = lsr16(a, &carry);
    a = lsr16(a, &carry);

    /* CMP $10; if different, move to the next word in the same row. */
    cmp16(a, dp10, &carry);
    if (a != dp10)
        x = (uint16_t)(x + 2u);

    a = read_word(memory, RAST_TERRAIN_WORD_BASE + x);

    if ((a & 0x2000u) != 0u)
    {
        uint16_t saved = a;
        uint16_t low = (uint16_t)(dp12 & 0x000Fu);

        cmp16(low, 8u, &carry);
        a = saved;
        if (carry)
            a |= 0x8000u;
    }

    /*
     * $36F3 CMP #$8000
     * $36F6 ORA $0C
     *
     * ORA does not alter carry, so carry describes the adjusted SECOND tile
     * while A returns the OR of both tile words.
     */
    cmp16(a, 0x8000u, &carry);
    a |= dp0C;

    out.word = a;
    out.carrySet = carry;
    return out;
}

int16_t Rastan_TerrainProbe37B1(
    const RastanTerrainProbeSetup *setup,
    int16_t inputA,
    const RastanTerrainMemory *memory)
{
    uint16_t y;
    uint16_t row;
    uint16_t cell0;
    uint16_t cell1;
    uint16_t address;
    uint16_t word;

    if (setup == 0)
        return 0;

    /*
     * Shipping $02:37B1:
     *   savedA = inputA
     *   y = inputA + $4C + $50 - 1
     *   BMI -> return inputA
     */
    y = (uint16_t)(
        (uint16_t)inputA
        + (uint16_t)setup->anchorY
        + (uint16_t)setup->raw50
        - 1u);
    if ((int16_t)y < 0)
        return inputA;

    row = (uint16_t)(y << 1);

    cell0 = (uint16_t)(
        ((uint16_t)((uint16_t)setup->anchorX + (uint16_t)setup->raw54)
         & 0xFFF0u) >> 3);
    address = (uint16_t)(
        cell0 + read_word(memory, RAST_TERRAIN_ROW_TABLE_BASE + row));
    word = read_word(memory, RAST_TERRAIN_WORD_BASE + address);

    if ((word & 0x0040u) != 0u)
        return inputA;
    if (word >= 0x8000u)
        return 0;

    cell1 = (uint16_t)(
        ((uint16_t)((uint16_t)setup->anchorX + (uint16_t)setup->raw56)
         & 0xFFF0u) >> 3);
    if (cell1 != cell0)
        address = (uint16_t)(address + 2u);

    word = read_word(memory, RAST_TERRAIN_WORD_BASE + address);
    if ((word & 0x0040u) != 0u)
        return inputA;
    if (word >= 0x8000u)
        return 0;

    return inputA;
}

static uint16_t clearance_common(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    uint16_t xParameter,
    bool positiveFlavor,
    const RastanTerrainMemory *memory)
{
    uint16_t a;
    uint16_t x;
    uint16_t dp10;
    uint16_t anchorX;
    uint16_t anchorY;
    bool carry;

    if (setup == 0)
        return 0;

    anchorX = (uint16_t)setup->anchorX;
    anchorY = shifted_origin((uint16_t)setup->anchorY, yShift);

    /* LDA $4C / CLC / ADC $50 / BMI returnParameter */
    a = anchorY;
    carry = false;
    a = adc16(a, (uint16_t)setup->raw50, &carry);
    if ((int16_t)a < 0)
        return xParameter;

    a = asl16(a, &carry);
    x = a;

    /*
     * Negative flavor uses $56; positive flavor uses $54.
     * Both then SEC / ADC $4A / CLC / ADC parameter.
     */
    a = (uint16_t)(positiveFlavor ? setup->raw54 : setup->raw56);
    carry = true;
    a = adc16(a, anchorX, &carry);

    carry = false;
    a = adc16(a, xParameter, &carry);

    a &= 0xFFF0u;
    a = lsr16(a, &carry);
    a = lsr16(a, &carry);
    a = lsr16(a, &carry);
    dp10 = a;

    a = adc16(
        a,
        read_word(memory, RAST_TERRAIN_ROW_TABLE_BASE + x),
        &carry);
    x = a;
    a = read_word(memory, RAST_TERRAIN_WORD_BASE + x);

    /* BIT #$0040 -> return input X parameter. */
    if ((a & 0x0040u) != 0u)
        return xParameter;

    /*
     * $3750 alone treats first-word bit $0800 as an explicit zero/CLC return.
     */
    if (positiveFlavor && (a & 0x0800u) != 0u)
        return 0u;

    cmp16(a, 0x8000u, &carry);
    a = 0;
    if (carry)
        return 0u;

    /*
     * Second vertical sample:
     *   LDA $4C
     *   ADC $52      ; carry is clear from CMP above
     *   ASL / TAX
     *   LDA $10
     *   ADC $E1A000,X   ; consumes ASL carry
     */
    a = anchorY;
    a = adc16(a, (uint16_t)setup->raw52, &carry);
    a = asl16(a, &carry);
    x = a;

    a = dp10;
    a = adc16(
        a,
        read_word(memory, RAST_TERRAIN_ROW_TABLE_BASE + x),
        &carry);
    x = a;
    a = read_word(memory, RAST_TERRAIN_WORD_BASE + x);

    if ((a & 0x0040u) != 0u)
        return xParameter;

    cmp16(a, 0x8000u, &carry);
    a = 0;
    if (carry)
        return 0u;

    return xParameter;
}

uint16_t Rastan_TerrainPrimitive36F9WithX(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    int16_t xParameter,
    const RastanTerrainMemory *memory)
{
    return clearance_common(setup, yShift, (uint16_t)xParameter, false, memory);
}

uint16_t Rastan_TerrainPrimitive3750WithX(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    int16_t xParameter,
    const RastanTerrainMemory *memory)
{
    return clearance_common(setup, yShift, (uint16_t)xParameter, true, memory);
}

uint16_t Rastan_TerrainPrimitive36F9(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    const RastanTerrainMemory *memory)
{
    return Rastan_TerrainPrimitive36F9WithX(setup, yShift, -4, memory);
}

uint16_t Rastan_TerrainPrimitive3750(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    const RastanTerrainMemory *memory)
{
    return Rastan_TerrainPrimitive3750WithX(setup, yShift, +2, memory);
}

RastanTerrain368CResult Rastan_TerrainPrimitiveSurfaceAdapter(
    const RastanTerrainProbeSetup *setup,
    int16_t xShift,
    int16_t yShift,
    void *user)
{
    RastanTerrainPrimitiveOpsContext *ctx =
        (RastanTerrainPrimitiveOpsContext *)user;

    return Rastan_TerrainPrimitive368C(
        setup, xShift, yShift, (ctx != 0) ? &ctx->memory : 0);
}

uint16_t Rastan_TerrainPrimitive36F9Adapter(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    void *user)
{
    RastanTerrainPrimitiveOpsContext *ctx =
        (RastanTerrainPrimitiveOpsContext *)user;

    return Rastan_TerrainPrimitive36F9(
        setup, yShift, (ctx != 0) ? &ctx->memory : 0);
}

uint16_t Rastan_TerrainPrimitive3750Adapter(
    const RastanTerrainProbeSetup *setup,
    int16_t yShift,
    void *user)
{
    RastanTerrainPrimitiveOpsContext *ctx =
        (RastanTerrainPrimitiveOpsContext *)user;

    return Rastan_TerrainPrimitive3750(
        setup, yShift, (ctx != 0) ? &ctx->memory : 0);
}

RastanTerrainProbeOps Rastan_TerrainPrimitiveProbeOps(
    RastanTerrainPrimitiveOpsContext *context)
{
    RastanTerrainProbeOps ops;
    ops.surface368C = Rastan_TerrainPrimitiveSurfaceAdapter;
    ops.clearance36F9 = Rastan_TerrainPrimitive36F9Adapter;
    ops.clearance3750 = Rastan_TerrainPrimitive3750Adapter;
    ops.user = context;
    return ops;
}

