/*
 CeimGS - Resident fish behavior

 Original fish action definitions and movement tables.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_resident_fish.h"

/* Shipping type-$48 Action1 table at $03:73AC. */
const uint16_t g_rastanFishActionHandlers[12] = {
    0x73C4, /* $00: delay before outbound half */
    0x73D6, /* $02 */
    0x740C, /* $04 */
    0x744B, /* $06 */
    0x748A, /* $08 */
    0x74D0, /* $0A */
    0x73C4, /* $0C: same delay code, then advances to $0E */
    0x7514, /* $0E */
    0x754E, /* $10 */
    0x7591, /* $12 */
    0x75D1, /* $14 */
    0x7615  /* $16 */
};

/*
 * Shipping constructor path:
 *   $5EEE -> $5EF8 -> fall-through $5F01
 *
 * $5EF8 obtains a random word via $D107 while preserving caller A/X/Y.
 * $5F01 allocates type $48 / shape set 2 and stores:
 *   XTRA3 = STEP2 = (rng & $001F) + 1
 *   XTRA4 = caller A (travel/phase extent)
 * $5EEE then stores XTRA2 = $0E0B (shape base).
 *
 * Proven fixed callers at $4E4D/$4EBC/$4EC8 pass XTRA4 extents
 * $0060/$0020/$0040 respectively.
 *
 * IMPORTANT CORRECTION:
 * $5F1D/$5F33/$5F49 are not Fish wrappers.  They call $5F5F, whose
 * allocator creates type $18.  Earlier Fish notes that associated those
 * wrappers with type $48 were stale and are superseded.
 */
