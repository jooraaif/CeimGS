/*
 CeimGS - Swinging rope rendering

 Reconstruct native rope shape placement and presentation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_swinging_rope_renderer.h"

#include <string.h>

static bool valid_memory(const RastanShapeExecMemory *m)
{
    return m != NULL
        && m->screen != NULL && m->screenSize >= RAST_SHAPE_SCREEN_BYTES
        && m->stack != NULL && m->stackSize >= RAST_SHAPE_STACK_BYTES;
}

static bool bank_read8(const uint8_t *bank03, size_t bank03Size,
                       uint16_t address, uint8_t *out)
{
    if (bank03 == NULL || out == NULL || (size_t)address >= bank03Size)
        return false;
    *out = bank03[address];
    return true;
}

static bool bank_read16(const uint8_t *bank03, size_t bank03Size,
                        uint16_t address, uint16_t *out)
{
    uint8_t lo, hi;
    if (!bank_read8(bank03, bank03Size, address, &lo)
        || !bank_read8(bank03, bank03Size, (uint16_t)(address + 1u), &hi))
        return false;
    *out = (uint16_t)((uint16_t)lo | ((uint16_t)hi << 8));
    return true;
}

static uint16_t screen_read16(const RastanShapeExecMemory *m, uint16_t a)
{
    return (uint16_t)((uint16_t)m->screen[a]
        | ((uint16_t)m->screen[(uint16_t)(a + 1u)] << 8));
}

static void screen_write16(RastanShapeExecMemory *m, uint16_t a, uint16_t v)
{
    m->screen[a] = (uint8_t)v;
    m->screen[(uint16_t)(a + 1u)] = (uint8_t)(v >> 8);
}

static void push8(RastanShapeExecMemory *m, uint16_t *sp, uint8_t v)
{
    m->stack[*sp] = v;
    *sp = (uint16_t)(*sp - 1u);
}

static void push16(RastanShapeExecMemory *m, uint16_t *sp, uint16_t v)
{
    push8(m, sp, (uint8_t)(v >> 8));
    push8(m, sp, (uint8_t)v);
}

static uint8_t pop8(const RastanShapeExecMemory *m, uint16_t *sp)
{
    *sp = (uint16_t)(*sp + 1u);
    return m->stack[*sp];
}

static uint16_t pop16(const RastanShapeExecMemory *m, uint16_t *sp)
{
    uint8_t lo = pop8(m, sp);
    uint8_t hi = pop8(m, sp);
    return (uint16_t)((uint16_t)lo | ((uint16_t)hi << 8));
}

static uint32_t pop_rtl_landing(const RastanShapeExecMemory *m, uint16_t *sp)
{
    uint16_t raw = pop16(m, sp);
    uint8_t bank = pop8(m, sp);
    return (((uint32_t)bank << 16) | (uint16_t)(raw + 1u)) & 0xFFFFFFu;
}

static bool selector_ok(uint16_t selectorEven)
{
    return (selectorEven & 1u) == 0u && selectorEven <= RAST_ROPE_SELECTOR_MAX;
}

static bool horizontal_visible(uint16_t x, uint16_t selectorEven)
{
    if ((x & 0x8000u) != 0u)
    {
        if (x < 0xFFC4u) /* x < -60 */
            return false;
        if (x >= 0xFFDDu) /* x >= -35 */
            return true;
        return selectorEven >= 0x0032u;
    }
    if (x >= 0x007Du) /* x >= 125 */
        return false;
    if (x < 0x005Bu) /* x < 91 */
        return true;
    return selectorEven < 0x002Eu;
}

RastanSwingingRopeRenderStatus Rastan_SwingingRopeRender(
    const uint8_t *bank03,
    size_t bank03Size,
    uint16_t selectorEven,
    uint16_t screenX,
    uint16_t screenY,
    uint16_t rawScreenOffset2A31,
    uint16_t callerCpuSp,
    RastanRestoreStackState *restoreState,
    RastanShapeExecMemory *memory,
    RastanSwingingRopeRenderResult *resultOut)
{
    RastanSwingingRopeRenderResult r;
    uint16_t yTop = (uint16_t)(screenY + 0x0018u);
    uint16_t clipBytes = 0u;
    uint16_t profileBase, profileNext, profileStart;
    uint16_t visibleBytes, visibleRows;
    uint16_t topDp, d, profileOperandBase;
    uint16_t sp, y;

    memset(&r, 0, sizeof(r));
    r.callerCpuSp = callerCpuSp;
    r.selectorEven = selectorEven;

    if (bank03 == NULL || restoreState == NULL || !valid_memory(memory))
        return RAST_ROPE_RENDER_BAD_ARGUMENT;
    if (!selector_ok(selectorEven))
        return RAST_ROPE_RENDER_BAD_SELECTOR;

    if ((yTop & 0x8000u) != 0u)
    {
        if (yTop < 0xFFA0u)
        {
            if (resultOut != NULL)
                *resultOut = r;
            return RAST_ROPE_RENDER_REJECTED;
        }
        clipBytes = (uint16_t)((uint16_t)(0u - yTop) << 1);
        yTop = 0u;
    }
    else if (yTop >= 0x0048u)
    {
        if (resultOut != NULL)
            *resultOut = r;
        return RAST_ROPE_RENDER_REJECTED;
    }

    if (!horizontal_visible(screenX, selectorEven))
    {
        if (resultOut != NULL)
            *resultOut = r;
        return RAST_ROPE_RENDER_REJECTED;
    }

    if (!bank_read16(bank03, bank03Size,
                     (uint16_t)(RAST_ROPE_POINTER_ADDR + selectorEven), &profileBase)
        || !bank_read16(bank03, bank03Size,
                        (uint16_t)(RAST_ROPE_POINTER_ADDR + selectorEven + 2u), &profileNext))
        return RAST_ROPE_RENDER_BAD_TABLE;
    if (profileBase < RAST_ROPE_PROFILE_ADDR
        || profileNext > RAST_ROPE_PROFILE_END_EXCLUSIVE
        || profileNext <= profileBase)
        return RAST_ROPE_RENDER_BAD_TABLE;

    profileStart = (uint16_t)(profileBase + clipBytes);
    if (profileStart >= profileNext)
        return RAST_ROPE_RENDER_REJECTED;
    visibleBytes = (uint16_t)(profileNext - profileStart);
    if ((visibleBytes & 1u) != 0u || visibleBytes == 0u || visibleBytes > 0x00FEu)
        return RAST_ROPE_RENDER_BAD_TABLE;
    visibleRows = (uint16_t)(visibleBytes >> 1);

    /* $021634 row table is $2000 + row*$00A0. */
    topDp = (uint16_t)(0x2000u + (uint16_t)(yTop * 0x00A0u));
    topDp = (uint16_t)(topDp + screenX + 0x0010u - rawScreenOffset2A31);
    d = (uint16_t)(topDp + (uint16_t)((visibleRows - 1u) * 0x00A0u));
    profileOperandBase = (uint16_t)(profileStart - 2u);

    r.threadStartSp = Rastan_RestoreProducerBegin(restoreState, callerCpuSp);
    sp = r.threadStartSp;

    /* X=1 in retail: Y is an 8-bit byte count walking bottom-to-top by two. */
    y = visibleBytes;
    while (y != 0u)
    {
        uint16_t rowAddr = (uint16_t)(profileOperandBase + y);
        uint8_t offset, index;
        uint16_t oldWord, maskWord, patternWord, newWord;
        if (!bank_read8(bank03, bank03Size, rowAddr, &offset)
            || !bank_read8(bank03, bank03Size, (uint16_t)(rowAddr + 1u), &index)
            || !bank_read16(bank03, bank03Size,
                            (uint16_t)(RAST_ROPE_MASK_ADDR + index), &maskWord)
            || !bank_read16(bank03, bank03Size,
                            (uint16_t)(RAST_ROPE_PATTERN_ADDR + index), &patternWord))
            return RAST_ROPE_RENDER_BAD_TABLE;
        if ((index & 1u) != 0u || index > 0x7Eu)
            return RAST_ROPE_RENDER_BAD_TABLE;

        oldWord = screen_read16(memory, (uint16_t)(d + offset));
        push16(memory, &sp, oldWord);
        newWord = (uint16_t)((oldWord & maskWord) | patternWord);
        screen_write16(memory, (uint16_t)(d + offset), newWord);
        ++r.screenWriteCount;
        ++r.savedWordCount;
        d = (uint16_t)(d - 0x00A0u);
        y = (uint16_t)(y - 2u);
    }

    /* Exact metadata appended by $9B30..$9B3E. */
    push8(memory, &sp, (uint8_t)visibleBytes); /* PHY with X=1 */
    push16(memory, &sp, profileOperandBase);   /* LDA patched $9B14 / PHA */
    push16(memory, &sp, d);                    /* PHD: one row above top */
    push8(memory, &sp, 0x03u);                 /* PHK */
    push16(memory, &sp, 0x9B4Bu);              /* PEA $9B4B -> RTL $03:9B4C */

    Rastan_RestoreProducerEnd(restoreState, sp);
    r.rendered = true;
    r.threadEndSp = sp;
    r.clipBytes = clipBytes;
    r.visibleProfileBytes = visibleBytes;
    r.profileOperandBase = profileOperandBase;
    r.topDp = topDp;
    r.bottomDp = (uint16_t)(topDp + (uint16_t)((visibleRows - 1u) * 0x00A0u));
    if (resultOut != NULL)
        *resultOut = r;
    return RAST_ROPE_RENDER_OK;
}

RastanSwingingRopeRenderStatus Rastan_SwingingRopeRestoreOne(
    const uint8_t *bank03,
    size_t bank03Size,
    uint16_t rawScreenOffset2A31,
    uint16_t threadSpAfterLanding,
    RastanShapeExecMemory *memory,
    RastanSwingingRopeRestoreOneResult *resultOut)
{
    RastanSwingingRopeRestoreOneResult r;
    uint16_t sp = threadSpAfterLanding;
    uint16_t d, profileOperandBase;
    uint8_t visibleBytes;
    uint16_t y;

    memset(&r, 0, sizeof(r));
    r.threadStartSp = threadSpAfterLanding;
    r.landingAddress = RAST_ROPE_RESTORE_LONG;
    if (bank03 == NULL || !valid_memory(memory))
        return RAST_ROPE_RENDER_BAD_ARGUMENT;

    d = pop16(memory, &sp);
    d = (uint16_t)(d + 0x00A0u + rawScreenOffset2A31);
    profileOperandBase = pop16(memory, &sp);
    visibleBytes = pop8(memory, &sp);
    if (visibleBytes == 0u || (visibleBytes & 1u) != 0u)
        return RAST_ROPE_RENDER_BAD_CHAIN;
    if ((uint32_t)profileOperandBase + (uint32_t)visibleBytes + 1u > bank03Size)
        return RAST_ROPE_RENDER_BAD_CHAIN;

    y = 2u;
    while (y < (uint16_t)visibleBytes + 2u)
    {
        uint8_t offset;
        uint16_t oldWord;
        if (!bank_read8(bank03, bank03Size, (uint16_t)(profileOperandBase + y), &offset))
            return RAST_ROPE_RENDER_BAD_CHAIN;
        oldWord = pop16(memory, &sp);
        screen_write16(memory, (uint16_t)(d + offset), oldWord);
        ++r.restoredWordCount;
        d = (uint16_t)(d + 0x00A0u);
        y = (uint16_t)(y + 2u);
    }

    r.profileOperandBase = profileOperandBase;
    r.visibleProfileBytes = visibleBytes;
    r.nextLandingAddress = pop_rtl_landing(memory, &sp);
    r.threadEndSp = sp;
    if (resultOut != NULL)
        *resultOut = r;
    return RAST_ROPE_RENDER_OK;
}

RastanSwingingRopeRenderStatus Rastan_RestorePortableMixed(
    const uint8_t *bank03,
    size_t bank03Size,
    const RastanShapeCodeBuffer *generatedCode,
    uint16_t rawScreenOffset2A31,
    uint16_t callerCpuSp,
    RastanRestoreStackState *restoreState,
    RastanShapeExecMemory *memory,
    RastanRestoreMixedResult *resultOut)
{
    RastanRestoreMixedResult r;
    uint16_t sentinelSp = 0xBEFFu;
    uint16_t sp;
    uint32_t target;

    memset(&r, 0, sizeof(r));
    if (bank03 == NULL || restoreState == NULL || !valid_memory(memory))
        return RAST_ROPE_RENDER_BAD_ARGUMENT;

    r.callerCpuSp = callerCpuSp;
    r.threadStartSp = restoreState->restoreSp;
    r.resetRestoreSp = RAST_RESTORE_SENTINEL_SP;
    restoreState->scratchCpuSp = callerCpuSp;

    /* Exact $ECCD sentinel: S=$BEFF; PHK; PEA $ECE2 -> S=$BEFC. */
    push8(memory, &sentinelSp, 0x03u);
    push16(memory, &sentinelSp, RAST_RESTORE_SENTINEL_RAW_RETURN);
    if (sentinelSp != RAST_RESTORE_SENTINEL_SP)
        return RAST_ROPE_RENDER_BAD_CHAIN;

    sp = restoreState->restoreSp;
    target = pop_rtl_landing(memory, &sp);
    while (target != RAST_SHAPE_RESTORE_SENTINEL_LONG)
    {
        ++r.restoreRecordCount;
        if (target == RAST_ROPE_RESTORE_LONG)
        {
            RastanSwingingRopeRestoreOneResult one;
            RastanSwingingRopeRenderStatus st = Rastan_SwingingRopeRestoreOne(
                bank03, bank03Size, rawScreenOffset2A31, sp, memory, &one);
            if (st != RAST_ROPE_RENDER_OK)
                return st;
            ++r.ropeRecordCount;
            r.restoredWordCount += one.restoredWordCount;
            sp = one.threadEndSp;
            target = one.nextLandingAddress;
        }
        else
        {
            RastanShapeRestoreOneResult one;
            RastanShapeExecStatus st;
            if (generatedCode == NULL)
                return RAST_ROPE_RENDER_BAD_CHAIN;
            st = Rastan_ShapeRestoreGeneratedOne(
                generatedCode, rawScreenOffset2A31, target, sp, memory, &one);
            if (st != RAST_SHAPE_EXEC_OK)
                return RAST_ROPE_RENDER_BAD_CHAIN;
            ++r.generatedRecordCount;
            r.restoredWordCount += one.restoredWordCount;
            sp = one.threadEndSp;
            target = one.nextLandingAddress;
        }
    }

    restoreState->restoreSp = RAST_RESTORE_SENTINEL_SP;
    if (resultOut != NULL)
        *resultOut = r;
    return RAST_ROPE_RENDER_OK;
}
