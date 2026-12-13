/*
 CeimGS - Player ground movement

 Reconstruct native ground support and movement decisions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_ground.h"

static uint16_t ReadWord(const RastanTerrainMemory *memory,
                         uint32_t address)
{
    if (!memory || !memory->readWord24)
        return 0u;
    return memory->readWord24(address & 0x00FFFFFFu, memory->user);
}

static uint16_t Adc16(uint16_t a, uint16_t b, bool *carry)
{
    const uint32_t sum = (uint32_t)a + (uint32_t)b + (*carry ? 1u : 0u);
    *carry = sum > 0xFFFFu;
    return (uint16_t)sum;
}

static uint16_t Asl16(uint16_t a, bool *carry)
{
    *carry = (a & 0x8000u) != 0u;
    return (uint16_t)(a << 1);
}

static uint16_t Lsr16(uint16_t a, bool *carry)
{
    *carry = (a & 1u) != 0u;
    return (uint16_t)(a >> 1);
}

static uint16_t AdjustHalfCellWord(uint16_t rawWord,
                                   uint16_t sampleX)
{
    if ((rawWord & RASTAN_PLAYER_GROUND_HALF_MASK) != 0u &&
        (sampleX & 0x000Fu) >= 8u) {
        rawWord |= RASTAN_PLAYER_GROUND_HIGH_MASK;
    }
    return rawWord;
}

static bool WordIsSupporting(uint16_t word)
{
    if (word >= RASTAN_PLAYER_GROUND_HIGH_MASK)
        return true;
    return (word & RASTAN_PLAYER_GROUND_HARD_MASK) != 0u;
}

RastanPlayerGroundProbeResult Rastan_PlayerGroundProbe9C4B(
    uint16_t playerX,
    uint16_t playerY,
    int16_t rawA4,
    const RastanTerrainMemory *memory)
{
    RastanPlayerGroundProbeResult out = {0};
    uint16_t a;
    uint16_t probeY;
    uint16_t leftX;
    uint16_t rightX;
    uint16_t firstColumnOffset;
    uint16_t mapOffset;
    uint16_t adjusted;
    uint16_t rowLookupIndex;
    bool carry;

    if (rawA4 < 0)
    {
        out.resultWord = 0x8000u;
        out.carry = true;
        return out;
    }

    /*
     * $9C54: LDA #25 / SEC / INC A / ADC playerY.
     * INC does not change C, therefore the probe is playerY + 27.
     */
    a = (uint16_t)RASTAN_PLAYER_GROUND_Y_BOTTOM;
    carry = true;
    a = (uint16_t)(a + 1u); /* INC A, carry preserved. */
    probeY = Adc16(a, playerY, &carry);

    /* ASL / TAX: the row table is word-indexed by 2*probeY. */
    a = Asl16(probeY, &carry);
    rowLookupIndex = a;

    /* First sample uses playerX-4, aligned to a 16-pixel cell. */
    carry = false;
    leftX = Adc16(playerX,
                  (uint16_t)(int16_t)RASTAN_PLAYER_GROUND_X_LEFT,
                  &carry);
    a = (uint16_t)(leftX & 0xFFF0u);
    a = Lsr16(a, &carry);
    a = Lsr16(a, &carry);
    a = Lsr16(a, &carry);
    firstColumnOffset = a;

    a = Adc16(firstColumnOffset,
              ReadWord(memory,
                       RASTAN_PLAYER_ROW_TABLE_BASE + rowLookupIndex),
              &carry);
    mapOffset = a;
    out.firstMapAddress = RASTAN_PLAYER_MAP_WORD_BASE + mapOffset;
    out.firstRawWord = ReadWord(memory, out.firstMapAddress);

    adjusted = AdjustHalfCellWord(out.firstRawWord, leftX);
    if (WordIsSupporting(adjusted))
    {
        out.resultWord = adjusted;
        out.carry = true;
        return out;
    }

    /*
     * Reaching the second sample implies shipping CMP #$8000 left C=0 and
     * BIT #$0040 preserved it.  ADC playerX+3 therefore consumes C=0.
     */
    carry = false;
    rightX = Adc16(playerX,
                   (uint16_t)RASTAN_PLAYER_GROUND_X_RIGHT,
                   &carry);
    a = (uint16_t)(rightX & 0xFFF0u);
    a = Lsr16(a, &carry);
    a = Lsr16(a, &carry);
    a = Lsr16(a, &carry);

    /* Retail increments X twice only if the right edge entered next cell. */
    if (a != firstColumnOffset)
        mapOffset = (uint16_t)(mapOffset + 2u);

    out.secondMapAddress = RASTAN_PLAYER_MAP_WORD_BASE + mapOffset;
    out.secondRawWord = ReadWord(memory, out.secondMapAddress);
    out.secondSampleRead = true;

    adjusted = AdjustHalfCellWord(out.secondRawWord, rightX);
    out.carry = WordIsSupporting(adjusted);

    /* AND $0C at $9CCF preserves Carry from the support classification. */
    out.resultWord = (uint16_t)(adjusted & out.firstRawWord);
    return out;
}

bool Rastan_PlayerGrounded9C4B(
    uint16_t playerX,
    uint16_t playerY,
    int16_t rawA4,
    const RastanTerrainMemory *memory)
{
    return Rastan_PlayerGroundProbe9C4B(
        playerX, playerY, rawA4, memory).carry;
}
