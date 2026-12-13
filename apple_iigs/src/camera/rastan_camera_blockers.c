/*
 CeimGS - Camera movement blockers

 Reconstruct the native limits and conditions that inhibit camera scrolling.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_camera_blockers.h"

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

static bool ReadBlockedWord(uint16_t columnOffset,
                            uint16_t rowLookupIndex,
                            bool carry,
                            const RastanTerrainMemory *memory)
{
    uint16_t a = columnOffset;
    uint16_t mapOffset;

    a = Adc16(a,
              ReadWord(memory,
                       RASTAN_CAMERA_ROW_TABLE_BASE + rowLookupIndex),
              &carry);
    mapOffset = a;
    a = ReadWord(memory, RASTAN_CAMERA_MAP_WORD_BASE + mapOffset);
    a &= RASTAN_CAMERA_BLOCK_MASK;

    /* Shipping `CMP #$4000` leaves carry set exactly when the bit is present. */
    return a >= RASTAN_CAMERA_BLOCK_MASK;
}

bool Rastan_CameraCheckRight(uint16_t virtualX,
                                  uint16_t virtualY,
                                  const RastanTerrainMemory *memory)
{
    uint16_t a;
    uint16_t probeX;
    uint16_t rowLookupIndex;
    bool carry = false;

    /* TXA / CLC / ADC #$007E / TAX */
    a = Adc16(virtualX, 0x007Eu, &carry);
    probeX = a;

    /* AND #$000F / CMP #8 / BCC clear-return. */
    a &= 0x000Fu;
    carry = a >= 8u;
    if (!carry)
        return false;

    /* TYA / ADC #$004F consumes carry=1 -> virtualY + $50. */
    a = virtualY;
    a = Adc16(a, 0x004Fu, &carry);
    a = Asl16(a, &carry);
    rowLookupIndex = a;

    /* Recover saved probeX, align to 16, then divide by 8 -> word offset. */
    a = (uint16_t)(probeX & 0xFFF0u);
    a = Lsr16(a, &carry);
    a = Lsr16(a, &carry);
    a = Lsr16(a, &carry);

    return ReadBlockedWord(a, rowLookupIndex, carry, memory);
}

bool Rastan_CameraCheckLeft(uint16_t virtualX,
                                 uint16_t virtualY,
                                 const RastanTerrainMemory *memory)
{
    uint16_t a;
    uint16_t rowLookupIndex;
    bool carry;

    /* TXA / AND #$000F / CMP #8 / BCS clear-return. */
    a = (uint16_t)(virtualX & 0x000Fu);
    carry = a >= 8u;
    if (carry)
        return false;

    /* BCS was not taken, so ADC #$0050 consumes carry=0. */
    a = virtualY;
    a = Adc16(a, 0x0050u, &carry);
    a = Asl16(a, &carry);
    rowLookupIndex = a;

    a = (uint16_t)(virtualX & 0xFFF0u);
    a = Lsr16(a, &carry);
    a = Lsr16(a, &carry);
    a = Lsr16(a, &carry);

    return ReadBlockedWord(a, rowLookupIndex, carry, memory);
}

bool Rastan_CameraCheckUp(uint16_t virtualX,
                               uint16_t virtualY,
                               const RastanTerrainMemory *memory)
{
    uint16_t a;
    uint16_t rowLookupIndex;
    bool carry;

    /* TYA / AND #$001F / CMP #$10 / BCS clear-return. */
    a = (uint16_t)(virtualY & 0x001Fu);
    carry = a >= 0x0010u;
    if (carry)
        return false;

    /* TYA / ASL: the ASL carry is intentionally consumed by ADC #$0040. */
    a = virtualY;
    a = Asl16(a, &carry);
    rowLookupIndex = a;

    a = virtualX;
    a = Adc16(a, 0x0040u, &carry);
    a &= 0xFFF0u;
    a = Lsr16(a, &carry);
    a = Lsr16(a, &carry);
    a = Lsr16(a, &carry);

    return ReadBlockedWord(a, rowLookupIndex, carry, memory);
}

bool Rastan_CameraCheckDown(uint16_t virtualX,
                                 uint16_t virtualY,
                                 const RastanTerrainMemory *memory)
{
    uint16_t a;
    uint16_t probeY;
    uint16_t columnOffset;
    uint16_t rowLookupIndex;
    bool carry = false;

    /* TYA / CLC / ADC #$009F / TAY */
    a = Adc16(virtualY, 0x009Fu, &carry);
    probeY = a;

    /* AND #$001F / CMP #4 / BCC clear-return. */
    a &= 0x001Fu;
    carry = a >= 4u;
    if (!carry)
        return false;

    /* TXA / ADC #$003F consumes carry=1 -> virtualX + $40. */
    a = virtualX;
    a = Adc16(a, 0x003Fu, &carry);
    a &= 0xFFF0u;
    a = Lsr16(a, &carry);
    a = Lsr16(a, &carry);
    a = Lsr16(a, &carry);
    columnOffset = a;

    /* TYA / TXY / ASL / TAX: row lookup index is 2*(virtualY+$9F). */
    a = probeY;
    a = Asl16(a, &carry);
    rowLookupIndex = a;

    return ReadBlockedWord(columnOffset, rowLookupIndex, carry, memory);
}

RastanCameraBlockers Rastan_CameraReadBlockers(
    uint16_t virtualX,
    uint16_t virtualY,
    const RastanTerrainMemory *memory)
{
    RastanCameraBlockers out;
    out.right = Rastan_CameraCheckRight(virtualX, virtualY, memory);
    out.left = Rastan_CameraCheckLeft(virtualX, virtualY, memory);
    out.up = Rastan_CameraCheckUp(virtualX, virtualY, memory);
    out.down = Rastan_CameraCheckDown(virtualX, virtualY, memory);
    return out;
}
