/*
 CeimGS - Dynamic control block runtime

 Manage reconstructed actor records and their runtime access.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcb_runtime.h"
#include "rastan_dcb_layout.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

static RastanDcbStore g_dcb;
/* $6A is the traversal bound; $6C is the separately maintained population
 * counter. A freed hole does not shorten the traversal bound. Do not
 * derive the retail population gate from the highest occupied slot. */
static uint16_t g_highWaterCount;
static uint16_t g_activeDcbCount;
static bool g_initialized;

static void ensure_initialized(void)
{
    if (!g_initialized)
        Rastan_DcbRuntimeReset();
}

static bool decode_index(RastanDcbIndex dcb, uint16_t *slotOut)
{
    uint16_t slot;

    if ((dcb & 1u) != 0u)
        return false;

    slot = (uint16_t)(dcb >> 1);
    if (slot >= RASTAN_DCB_SLOTS)
        return false;

    if (slotOut != NULL)
        * slotOut = slot;
    return true;
}

static void clear_nonidentity_lanes(uint16_t slot)
{
    /*
     * $03:382D..$3853 clears every lane other than TYPE/POSX/POSY.
     * Keep this explicit rather than memset-ing the complete slot so that the
     * shipping identity/position writes remain mechanically visible.
     */
    g_dcb.shapeSet[slot] = 0;
    g_dcb.field2BB1[slot] = 0;
    g_dcb.action1[slot] = 0;
    g_dcb.action2[slot] = 0;
    g_dcb.step1[slot] = 0;
    g_dcb.step2[slot] = 0;
    g_dcb.face[slot] = 0;
    g_dcb.autoTimer[slot] = 0;
    g_dcb.xtra1[slot] = 0;
    g_dcb.xtra2[slot] = 0;
    g_dcb.xtra3[slot] = 0;
    g_dcb.xtra4[slot] = 0;
    g_dcb.xtra5[slot] = 0;
}

void Rastan_DcbRuntimeReset(void)
{
    uint16_t i;

    memset(&g_dcb, 0, sizeof(g_dcb));

    /*
     * The dispatcher treats bit15 of DCBTYPE as inactive. $FFFF is the
     * destruction value observed throughout RASTAN1.
     */
    for (i = 0; i < RASTAN_DCB_SLOTS; ++i)
        g_dcb.type[i] = 0xFFFFu;

    g_highWaterCount = 0;
    g_activeDcbCount = 0;
    g_initialized = true;
}

void Rastan_DcbRuntimeInitPlayerBase(void)
{
    ensure_initialized();

    /*
     * Shipping $02:8B5E:
     *   LDA #1
     *   STA $6A
     *   STA $6C
     *   STA $2B39       ; slot-0 draw priority
     *   STZ $2AC1       ; slot-0 type = player
     *   STZ ACT1/ACT2/STEP1/STEP2
     *   STZ XTRA2/XTRA3/XTRA4/XTRA5
     *   STZ $2F71       ; timer
     *
     * LIFE/FACE/POSX/POSY/XTRA1 are not cleared by this local block.
     */
    g_highWaterCount = 1u;
    /* Slot 0 is made active immediately below, so population starts at 1. */
    g_activeDcbCount = 1u;

    g_dcb.shapeSet[0] = 1u;
    g_dcb.type[0] = 0u;
    g_dcb.action1[0] = 0u;
    g_dcb.action2[0] = 0u;
    g_dcb.step1[0] = 0u;
    g_dcb.step2[0] = 0u;
    g_dcb.xtra2[0] = 0u;
    g_dcb.xtra3[0] = 0u;
    g_dcb.xtra4[0] = 0u;
    g_dcb.xtra5[0] = 0u;
    g_dcb.autoTimer[0] = 0u;
}

RastanDcbIndex Rastan_DcbAlloc(RastanDcbType type, int16_t x, int16_t y)
{
    uint16_t slot;

    ensure_initialized();

    /*
     * $02:3807:
     *   INC $6C        ; active DCB population, including player slot 0
     *   highWater*2 -> temporary byte limit
     *   X=0
     *   scan DCBTYPE,X ascending while nonnegative
     *   if X reaches old high-water limit: INC highWater
     *
     * Therefore the allocator reuses the FIRST inactive slot in ascending
     * order; only exhaustion of the existing high-water range grows it.
     */
    ++g_activeDcbCount;

    for (slot = 0; slot < g_highWaterCount; ++slot)
    {
        if ((int16_t)g_dcb.type[slot] < 0)
            break;
    }

    if (slot == g_highWaterCount)
    {
        /*
         * Shipping $3807 contains no local capacity guard. The host façade
         * cannot safely write beyond the proven 60-slot store, so overflow is
         * reported with an explicit invalid handle rather than inventing wrap.
         */
        if (slot >= RASTAN_DCB_SLOTS)
            return RASTAN_DCB_INVALID_INDEX;
        ++g_highWaterCount;
    }

    g_dcb.type[slot] = type;
    g_dcb.posX[slot] = (uint16_t)x;
    g_dcb.posY[slot] = (uint16_t)y;
    clear_nonidentity_lanes(slot);

    return (RastanDcbIndex)(slot << 1);
}

/* Mark the slot inactive only. Original callers explicitly decrement $6C
 * at their own retirement sites; combining both operations here would
 * double-decrement callers that already own that side effect. */
void Rastan_DcbFree(RastanDcbIndex dcb)
{
    uint16_t slot;

    ensure_initialized();
    if (!decode_index(dcb, &slot))
        return;

    /*
     * Common shipping terminal paths use the negative type sentinel.
     * They do not shrink the high-water counter and generally do not clear
     * the remaining per-slot lanes.
     */
    g_dcb.type[slot] = 0xFFFFu;
}

/* Controllers work on a value copy assembled from the parallel DCB lanes.
 * The view is not a live pointer; intervening callbacks can modify its
 * backing slot, so a later whole-view write must respect those changes. */
RastanDcbView Rastan_DcbRead(RastanDcbIndex dcb)
{
    RastanDcbView v;
    uint16_t slot;

    ensure_initialized();
    memset(&v, 0, sizeof(v));
    v.type = 0xFFFFu;

    if (!decode_index(dcb, &slot))
        return v;

    v.type = g_dcb.type[slot];
    v.x = (int16_t)g_dcb.posX[slot];
    v.y = (int16_t)g_dcb.posY[slot];
    v.action1 = g_dcb.action1[slot];
    v.action2 = g_dcb.action2[slot];
    v.step1 = g_dcb.step1[slot];
    v.step2 = g_dcb.step2[slot];
    v.timer = g_dcb.autoTimer[slot];
    v.life = g_dcb.field2BB1[slot];
    v.shapeSet = g_dcb.shapeSet[slot];
    v.face = g_dcb.face[slot];
    v.xtra1 = g_dcb.xtra1[slot];
    v.xtra2 = g_dcb.xtra2[slot];
    v.xtra3 = g_dcb.xtra3[slot];
    v.xtra4 = g_dcb.xtra4[slot];
    v.xtra5 = g_dcb.xtra5[slot];
    return v;
}

void Rastan_DcbWrite(RastanDcbIndex dcb, const RastanDcbView *v)
{
    uint16_t slot;

    ensure_initialized();
    if (v == NULL || !decode_index(dcb, &slot))
        return;

    g_dcb.type[slot] = v->type;
    g_dcb.posX[slot] = (uint16_t)v->x;
    g_dcb.posY[slot] = (uint16_t)v->y;
    g_dcb.action1[slot] = v->action1;
    g_dcb.action2[slot] = v->action2;
    g_dcb.step1[slot] = v->step1;
    g_dcb.step2[slot] = v->step2;
    g_dcb.autoTimer[slot] = v->timer;
    g_dcb.field2BB1[slot] = v->life;
    g_dcb.shapeSet[slot] = v->shapeSet;
    g_dcb.face[slot] = v->face;
    g_dcb.xtra1[slot] = v->xtra1;
    g_dcb.xtra2[slot] = v->xtra2;
    g_dcb.xtra3[slot] = v->xtra3;
    g_dcb.xtra4[slot] = v->xtra4;
    g_dcb.xtra5[slot] = v->xtra5;
}

uint16_t Rastan_DcbHighWaterCount(void)
{
    ensure_initialized();
    return g_highWaterCount;
}

uint16_t Rastan_DcbActiveCount(void)
{
    ensure_initialized();
    return g_activeDcbCount;
}

void Rastan_DcbActiveCountDecrement(void)
{
    ensure_initialized();
    --g_activeDcbCount;
}

uint16_t Rastan_DcbRawCounter6C(void)
{
    return Rastan_DcbActiveCount();
}

void Rastan_DcbRawCounter6CDecrement(void)
{
    Rastan_DcbActiveCountDecrement();
}

typedef struct RastanDcbRawLane
{
    uint16_t base;
    uint16_t *words;
} RastanDcbRawLane;

/* Raw native-address reads and typed DCB views share the same backing
 * storage. This prevents a second stale copy of actor state when a
 * reconstructed callback accesses an original lane address. */
static bool raw_lane_word(uint32_t address, uint16_t **wordOut)
{
    RastanDcbRawLane lanes[] =
    {
        { 0x2AC1u, g_dcb.type },
        { 0x2B39u, g_dcb.priority },
        { 0x2BB1u, g_dcb.field2BB1 },
        { 0x2C29u, g_dcb.action1 },
        { 0x2CA1u, g_dcb.action2 },
        { 0x2D19u, g_dcb.step1 },
        { 0x2D91u, g_dcb.step2 },
        { 0x2E09u, g_dcb.face },
        { 0x2E81u, g_dcb.posX },
        { 0x2EF9u, g_dcb.posY },
        { 0x2F71u, g_dcb.autoTimer },
        { 0x2FE9u, g_dcb.xtra1 },
        { 0x3061u, g_dcb.xtra2 },
        { 0x30D9u, g_dcb.xtra3 },
        { 0x3151u, g_dcb.xtra4 },
        { 0x31C9u, g_dcb.xtra5 }
    };
    uint32_t a = address & UINT32_C(0x00FFFFFF);
    size_t i;

    if ((a >> 16) != 0x02u)
        return false;
    a &= UINT32_C(0x0000FFFF);

    for (i = 0u; i < sizeof(lanes) / sizeof(lanes[0]); ++i)
    {
        const uint32_t base = lanes[i].base;
        if (a >= base && a <= base + (RASTAN_DCB_SLOTS - 1u) * 2u &&
            ((a - base) & 1u) == 0u)
        {
            if (wordOut != NULL)
            * wordOut = &lanes[i].words[(a - base) / 2u];
            return true;
        }
    }
    return false;
}

bool Rastan_DcbRawRead16(uint32_t address, uint16_t *valueOut)
{
    uint16_t *word;
    const uint32_t a = address & UINT32_C(0x00FFFFFF);

    ensure_initialized();
    if (valueOut == NULL)
        return false;
    if (a == UINT32_C(0x00006A))
    {
        *valueOut = g_highWaterCount;
        return true;
    }
    if (a == UINT32_C(0x00006C))
    {
        *valueOut = g_activeDcbCount;
        return true;
    }
    if (!raw_lane_word(a, &word))
        return false;
    *valueOut = *word;
    return true;
}

bool Rastan_DcbRawWrite16(uint32_t address, uint16_t value)
{
    uint16_t *word;
    const uint32_t a = address & UINT32_C(0x00FFFFFF);

    ensure_initialized();
    if (a == UINT32_C(0x00006A))
    {
        if (value > RASTAN_DCB_SLOTS)
            return false;
        g_highWaterCount = value;
        return true;
    }
    if (a == UINT32_C(0x00006C))
    {
        g_activeDcbCount = value;
        return true;
    }
    if (!raw_lane_word(a, &word))
        return false;
    *word = value;
    return true;
}

void Rastan_DcbTickAutoTimers(void)
{
    uint16_t slot;

    ensure_initialized();

    /*
     * $02:33F2+ dispatch loop walks from highWater-1 down to zero.
     * DEC $2F71,X occurs before LDX DCBTYPE,Y / BMI inactive.
     */
    slot = g_highWaterCount;
    while (slot != 0u)
    {
        --slot;
        g_dcb.autoTimer[slot] =
            (uint16_t)(g_dcb.autoTimer[slot] - 1u);
    }
}


/* Capture the scan bound once, then read each slot's current type when
 * reached. Allocation into a lower, not-yet-visited slot can therefore
 * run in this pass; extending the high-water mark cannot extend it.
 * Slot zero (player) is visited last. */
void Rastan_DcbDispatchScan(RastanDcbDispatchFn dispatch, void *user)
{
    uint16_t slot;

    ensure_initialized();

    /*
     * Shipping $02:33F1..$3413 after initial highWater*2 publication:
     *   highWater*2 -> current byte limit
     *   walk Y downward by 2
     *   TYX
     *   DEC $2F71,X
     *   LDX DCBTYPE,Y
     *   BMI next
     *   STY CURRENT_DCB
     *   LDA DCB draw priority $2B39,Y
     *   ASL
     *   STA DP-$42 draw-queue selector
     *   JMP ($3414,X)
     *
     * The host callback replaces only the final dynamic JMP.
     */
    slot = g_highWaterCount;
    while (slot != 0u)
    {
        RastanDcbType type;

        --slot;
        g_dcb.autoTimer[slot] =
            (uint16_t)(g_dcb.autoTimer[slot] - 1u);

        type = g_dcb.type[slot];
        if ((int16_t)type < 0)
            continue;

        if (dispatch != NULL)
        {
            dispatch(
                (RastanDcbIndex)(slot << 1),
                type,
                (uint16_t)(g_dcb.priority[slot] << 1),
                user);
        }
    }
}
