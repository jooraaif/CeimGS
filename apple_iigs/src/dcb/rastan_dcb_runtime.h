/*
 CeimGS - Dynamic control block runtime interface

 Types and declarations for dynamic control block runtime.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCB_RUNTIME_H
#define RASTAN_DCB_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>

typedef uint16_t RastanDcbIndex;
typedef uint16_t RastanDcbType;
typedef uint16_t RastanShapeId;

enum
{
    /* Shipping DCB references are even byte offsets: 0,2,4,...,118. */
    RASTAN_DCB_INVALID_INDEX = 0xFFFFu
};

/*
 * Semantic façade over the original parallel DCB arrays.
 * This is intentionally NOT claimed to be the original source struct.
 *
 * `life`
 *     Compatibility name for shipping field $2BB1. The field is HP only
 *     for classes whose handlers prove subtractive health semantics.
 *
 * `timer`
 *     Compatibility name for shipping field $2F71. The common dispatcher
 *     decrements this word before testing DCBTYPE, so every slot below the
 *     current high-water mark is decremented once per dispatcher scan,
 *     including inactive/free slots.
 *
 * `face`
 *     Raw shipping field $2E09. Direction/render interpretation remains
 *     class-specific.
 *
 * `xtra1..xtra5`
 *     Neutral class-local parameter/scratch lanes.
 */
typedef struct RastanDcbView
{
    RastanDcbType type;
    int16_t x, y;

    uint16_t action1, action2;
    uint16_t step1, step2;

    uint16_t timer;
    uint16_t life;

    /*
     * Shipping $2B39 is draw priority / queue class (Pass 48).
     * `shapeSet` is retained only as a source-compatibility alias for older
     * reconstruction modules that predate that correction.
     */
    union
    {
        uint16_t priority;
        uint16_t shapeSet;
    };
    uint16_t face;

    uint16_t xtra1;
    uint16_t xtra2;
    uint16_t xtra3;
    uint16_t xtra4;
    uint16_t xtra5;
} RastanDcbView;

/*
 * Host reset helper. Shipping stage/game initialization establishes inactive
 * type words and the high-water counter outside allocator $3807.
 */
void Rastan_DcbRuntimeReset(void);

/*
 * Shipping player-slot bootstrap at $02:8B5E.
 * This establishes the permanent slot-zero player DCB.  Shipping writes
 * both the high-water count and active DCB population count (DP $6C) to 1.
 */
void Rastan_DcbRuntimeInitPlayerBase(void);

/*
 * Shipping allocator $02:3807 semantics.
 *
 * The returned RastanDcbIndex is the SHIPPING EVEN BYTE OFFSET, not a compact
 * host array index. Example: slot 7 is returned as 14.
 */
RastanDcbIndex Rastan_DcbAlloc(RastanDcbType type, int16_t x, int16_t y);

/* Shipping destruction convention: mark DCBTYPE negative ($FFFF). */
void Rastan_DcbFree(RastanDcbIndex dcb);

RastanDcbView Rastan_DcbRead(RastanDcbIndex dcb);
void Rastan_DcbWrite(RastanDcbIndex dcb, const RastanDcbView *v);

/* Shipping dispatcher/high-water observability for integration tests. */
uint16_t Rastan_DcbHighWaterCount(void);

/*
 * Pass 137: DP $6C is the active DCB population count, including the
 * permanent player slot 0.  It is distinct from the high-water count $6A:
 * inactive holes do not shrink $6A, while every proven terminal free
 * decrements $6C.
 */
uint16_t Rastan_DcbActiveCount(void);
void Rastan_DcbActiveCountDecrement(void);

/* Compatibility aliases retained for pre-Pass-137 callers. */
uint16_t Rastan_DcbRawCounter6C(void);
void Rastan_DcbRawCounter6CDecrement(void);

/*
 * Pass273: byte-addressable bridge for already-reconstructed resident owners
 * that operate over the original parallel DCB memory ABI (notably the
 * Pass150 fixed-callback executor). Only DP $6A/$6C and the proven bank-$02
 * DCB lane addresses are accepted. Addresses are 24-bit Apple IIgs addresses.
 */
bool Rastan_DcbRawRead16(uint32_t address, uint16_t *valueOut);
bool Rastan_DcbRawWrite16(uint32_t address, uint16_t value);

/*
 * Execute only the common dispatcher's proven pre-handler timer scan:
 * descending over the current high-water range, decrementing $2F71 for every
 * visited slot before DCBTYPE activity is tested.
 */
void Rastan_DcbTickAutoTimers(void);

typedef void (*RastanDcbDispatchFn)(
    RastanDcbIndex dcb,
    RastanDcbType type,
    uint16_t drawQueueSelector,
    void *user);

/*
 * Exact common dispatcher scan semantics from $02:33F1..$3413.
 *
 * For every high-water slot, descending:
 *   1. decrement raw $2F71;
 *   2. skip if DCBTYPE is negative;
 *   3. expose the even-byte-offset as current DCB;
 *   4. expose draw priority $2B39<<1 as the DP-$42 draw-queue selector;
 *   5. invoke the portable handler-routing callback.
 */
void Rastan_DcbDispatchScan(RastanDcbDispatchFn dispatch, void *user);

#endif
