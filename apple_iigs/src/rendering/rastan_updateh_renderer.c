/*
 CeimGS - Horizontal tile updates

 Reconstruct native horizontal scrolling tile rendering.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_updateh_renderer.h"

#include <string.h>

typedef struct UpdateHExec
{
    RastanUpdateHReadWord24 readWord24;
    RastanUpdateHWriteWord16 writeWord16;
    void *user;
    uint16_t stack;
    RastanUpdateHResult result;
} UpdateHExec;

static bool push_word(UpdateHExec *exec, uint16_t value, bool payload)
{
    uint16_t address;

    address = (uint16_t)(exec->stack - 1u);
    if (!exec->writeWord16(address, value, exec->user))
        return false;

    if (exec->result.wordsWritten == 0u)
        exec->result.firstWriteAddress = address;
    exec->result.lastWriteAddress = address;
    ++exec->result.wordsWritten;
    if (payload)
        ++exec->result.payloadWordsWritten;
    exec->stack = (uint16_t)(exec->stack - 2u);
    return true;
}

static uint16_t set_row_base(UpdateHExec *exec,
                             uint16_t mapPointer,
                             uint16_t charRowByteOffset,
                             uint8_t *outBank)
{
    const uint16_t rawRow = exec->readWord24(
        RASTAN_UPDATEH_MAP_PREV24 + mapPointer, exec->user);
    const uint16_t rawMap = exec->readWord24(
        RASTAN_UPDATEH_MAP24 + mapPointer, exec->user);
    const uint16_t tileRowAddress = (uint16_t)(
        ((uint16_t)((rawRow & UINT16_C(0x7F00)) | charRowByteOffset)) << 1);
    const uint16_t carry = (rawMap & UINT16_C(0x8000)) != 0u ? 1u : 0u;
    const uint16_t bankToken = (uint16_t)(
        (uint16_t)(rawMap << 1) + UINT16_C(0x0400) + carry);

    *outBank = (uint8_t)(bankToken >> 8);
    return tileRowAddress;
}

static bool push_set_offsets(UpdateHExec *exec,
                             uint16_t mapPointer,
                             uint16_t charRowByteOffset,
                             int firstOffset,
                             int lastOffset)
{
    uint8_t bank;
    uint16_t rowBase;
    int offset;

    rowBase = set_row_base(exec, mapPointer, charRowByteOffset, &bank);
    for (offset = firstOffset; offset >= lastOffset; offset -= 2)
    {
        const uint16_t value = exec->readWord24(
            ((uint32_t)bank << 16) |
            (uint16_t)(rowBase + (uint16_t)offset),
            exec->user);
        if (!push_word(exec, value, true))
            return false;
    }
    return true;
}

bool Rastan_UpdateHExecute(
    const RastanUpdateHRequest *request,
    RastanUpdateHReadWord24 readWord24,
    RastanUpdateHWriteWord16 writeWord16,
    void *user,
    RastanUpdateHResult *outResult)
{
    UpdateHExec exec;
    uint16_t xMinus2;
    uint16_t xOffset;
    uint16_t charRowByteOffset;
    uint16_t mapPointer;
    uint16_t remaining;

    if (request == NULL || readWord24 == NULL || writeWord16 == NULL ||
        request->lineCount == 0u)
        return false;

    memset(&exec, 0, sizeof(exec));
    exec.readWord24 = readWord24;
    exec.writeWord16 = writeWord16;
    exec.user = user;
    exec.stack = request->stackAddress;

    charRowByteOffset = (uint16_t)(((uint16_t)(request->worldY << 1) &
                                     UINT16_C(0x003E)) << 2);
    xMinus2 = (uint16_t)(request->worldX - 2u);
    mapPointer = (uint16_t)(
        (uint16_t)((xMinus2 & UINT16_C(0xFFF0)) >> 3) +
        readWord24(RASTAN_UPDATEH_ROW_LOOKUP24 +
                   (uint32_t)((uint16_t)(request->worldY << 1)),
                   user));
    xOffset = (uint16_t)(xMinus2 & UINT16_C(0x000E));
    remaining = request->lineCount;

    for (;;)
    {
        uint16_t cellPointer = mapPointer;
        unsigned fullCell;

        /* Self-modified first jump at $E764: xOffset..0 from rightmost cell. */
        if (!push_set_offsets(&exec, cellPointer, charRowByteOffset,
                              (int)xOffset, 0))
            return false;
        cellPointer = (uint16_t)(cellPointer - 2u);

        /* DP $14 starts at 8; the first partial counts as the first block. */
        for (fullCell = 0u; fullCell < 7u; ++fullCell)
        {
            if (!push_set_offsets(&exec, cellPointer, charRowByteOffset, 14, 0))
                return false;
            cellPointer = (uint16_t)(cellPointer - 2u);
        }

        /* Self-modified second jump at $E7DC: 14..xOffset+2 from ninth cell. */
        if (xOffset < 14u)
        {
            if (!push_set_offsets(&exec, cellPointer, charRowByteOffset,
                                  14, (int)xOffset + 2))
                return false;
        }

        /* Final retail PEA #$0000: one explicit edge word per scanline. */
        if (!push_word(&exec, 0u, false))
            return false;

        --remaining;
        if (remaining == 0u)
            break;

        /* TSC / CLC / ADC #$0122 / TCS after 65 16-bit pushes. */
        exec.stack = (uint16_t)(exec.stack + UINT16_C(0x0122));

        charRowByteOffset = (uint16_t)(charRowByteOffset + 8u);
        if (charRowByteOffset >= UINT16_C(0x0100)) {
            charRowByteOffset = 0u;
            mapPointer = (uint16_t)(mapPointer + request->mapWidthBytes);
        }
    }

    exec.result.finalMapPointer = mapPointer;
    exec.result.finalCharRowByteOffset = charRowByteOffset;
    if (outResult != NULL)
        *outResult = exec.result;
    return true;
}
