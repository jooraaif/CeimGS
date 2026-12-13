/*
 CeimGS - Vertical tile updates

 Reconstruct native vertical scrolling tile rendering.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_updatev_renderer.h"

#include <string.h>

typedef struct UpdateVWalk
{
    uint16_t mapPointer;
    uint16_t charLine;
    uint16_t xOffset;
} UpdateVWalk;

static UpdateVWalk begin_walk(const RastanUpdateVRequest *request,
                              RastanUpdateVReadWord24 readWord24,
                              void *user)
{
    UpdateVWalk walk;
    const uint16_t rowIndex = (uint16_t)(request->worldY << 1);
    const uint16_t columnOffset =
        (uint16_t)((request->worldX & UINT16_C(0xFFF0)) >> 3);

    walk.mapPointer = (uint16_t)(
        readWord24(RASTAN_UPDATEV_ROW_LOOKUP24 + rowIndex, user) +
        columnOffset);
    walk.charLine = (uint16_t)(request->worldY & UINT16_C(0x001F));
    walk.xOffset = (uint16_t)(request->worldX & UINT16_C(0x000F));
    return walk;
}

static uint32_t set_word_address(const UpdateVWalk *walk,
                                 RastanUpdateVReadWord24 readWord24,
                                 void *user)
{
    const uint16_t rawMap = readWord24(
        RASTAN_UPDATEV_MAP24 + walk->mapPointer, user);
    const uint16_t rawRow = readWord24(
        RASTAN_UPDATEV_MAP_PREV24 + walk->mapPointer, user);
    const uint16_t carry = (rawMap & UINT16_C(0x8000)) != 0u ? 1u : 0u;
    const uint16_t bankToken = (uint16_t)(
        (uint16_t)(rawMap << 1) + UINT16_C(0x0400) + carry);
    const uint8_t bank = (uint8_t)(bankToken >> 8);
    const uint16_t rowBase = (uint16_t)(
        (uint16_t)(rawRow & UINT16_C(0x7F00)) << 1);
    const uint16_t address = (uint16_t)(
        rowBase + (uint16_t)(walk->charLine << 4) + walk->xOffset);

    return ((uint32_t)bank << 16) | address;
}

static void advance_walk(UpdateVWalk *walk, uint16_t mapWidthBytes)
{
    walk->charLine = (uint16_t)(walk->charLine + 1u);
    if (walk->charLine == 32u)
    {
        walk->charLine = 0u;
        walk->mapPointer = (uint16_t)(walk->mapPointer + mapWidthBytes);
    }
}

static bool execute_v2(const RastanUpdateVRequest *request,
                       RastanUpdateVReadWord24 readWord24,
                       RastanUpdateVWriteWord16 writeWord16,
                       void *user,
                       RastanUpdateVResult *outResult)
{
    RastanUpdateVResult result;
    UpdateVWalk walk;
    uint16_t screen;
    unsigned line;

    if (request == NULL || readWord24 == NULL || writeWord16 == NULL ||
        request->mapWidthBytes == 0u)
        return false;

    memset(&result, 0, sizeof(result));
    walk = begin_walk(request, readWord24, user);
    screen = request->screenAddress;

    for (line = 0u; line < RASTAN_UPDATEV_LINES; ++line)
    {
        const uint16_t value = readWord24(
            set_word_address(&walk, readWord24, user), user);
        if (!writeWord16(screen, value, user))
            return false;

        if (result.wordsWritten == 0u)
            result.firstWriteAddress = screen;
        result.lastWriteAddress = screen;
        ++result.wordsWritten;
        ++result.linesRendered;

        if (line + 1u == RASTAN_UPDATEV_LINES)
            break;
        screen = (uint16_t)(screen + RASTAN_UPDATEV_SCREEN_STRIDE);
        advance_walk(&walk, request->mapWidthBytes);
    }

    result.finalMapPointer = walk.mapPointer;
    result.finalCharLine = walk.charLine;
    if (outResult != NULL)
        *outResult = result;
    return true;
}

bool Rastan_UpdateV2Execute(
    const RastanUpdateVRequest *request,
    RastanUpdateVReadWord24 readWord24,
    RastanUpdateVWriteWord16 writeWord16,
    void *user,
    RastanUpdateVResult *outResult)
{
    return execute_v2(request, readWord24, writeWord16, user, outResult);
}

bool Rastan_UpdateV4Execute(
    const RastanUpdateVRequest *request,
    RastanUpdateVReadWord24 readWord24,
    RastanUpdateVWriteWord16 writeWord16,
    void *user,
    RastanUpdateVResult *outResult)
{
    RastanUpdateVResult result;
    UpdateVWalk walk;
    uint16_t screen;
    unsigned line;

    if (request == NULL || readWord24 == NULL || writeWord16 == NULL ||
        request->mapWidthBytes == 0u)
        return false;

    /* Retail $CCD1 delegates the X mod 16 == 14 boundary to two V2 calls. */
    if ((request->worldX & UINT16_C(0x000F)) == UINT16_C(0x000E)) {
        RastanUpdateVRequest second = *request;
        RastanUpdateVResult left;
        RastanUpdateVResult right;

        if (!execute_v2(request, readWord24, writeWord16, user, &left))
            return false;
        second.screenAddress = (uint16_t)(second.screenAddress + 2u);
        second.worldX = (uint16_t)(second.worldX + 2u);
        if (!execute_v2(&second, readWord24, writeWord16, user, &right))
            return false;

        memset(&result, 0, sizeof(result));
        result.linesRendered = left.linesRendered;
        result.wordsWritten = left.wordsWritten + right.wordsWritten;
        result.firstWriteAddress = left.firstWriteAddress;
        result.lastWriteAddress = right.lastWriteAddress;
        result.finalMapPointer = right.finalMapPointer;
        result.finalCharLine = right.finalCharLine;
        result.usedSplitV2Path = true;
        if (outResult != NULL)
            *outResult = result;
        return true;
    }

    memset(&result, 0, sizeof(result));
    walk = begin_walk(request, readWord24, user);
    screen = request->screenAddress;

    for (line = 0u; line < RASTAN_UPDATEV_LINES; ++line)
    {
        const uint32_t setAddress = set_word_address(&walk, readWord24, user);
        const uint16_t first = readWord24(setAddress, user);
        const uint16_t second = readWord24(
            (setAddress & UINT32_C(0xFF0000)) |
            (uint16_t)((uint16_t)setAddress + 2u), user);

        if (!writeWord16(screen, first, user) ||
            !writeWord16((uint16_t)(screen + 2u), second, user))
            return false;

        if (result.wordsWritten == 0u)
            result.firstWriteAddress = screen;
        result.lastWriteAddress = (uint16_t)(screen + 2u);
        result.wordsWritten += 2u;
        ++result.linesRendered;

        if (line + 1u == RASTAN_UPDATEV_LINES)
            break;
        screen = (uint16_t)(screen + RASTAN_UPDATEV_SCREEN_STRIDE);
        advance_walk(&walk, request->mapWidthBytes);
    }

    result.finalMapPointer = walk.mapPointer;
    result.finalCharLine = walk.charLine;
    if (outResult != NULL)
        *outResult = result;
    return true;
}
