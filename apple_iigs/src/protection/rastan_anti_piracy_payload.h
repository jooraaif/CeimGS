/*
 CeimGS - Original protection-related routines interface

 Types and declarations for original protection-related routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_ANTI_PIRACY_PAYLOAD_H
#define RASTAN_ANTI_PIRACY_PAYLOAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Final-retail phase-0 anti-piracy payload publication.
 *
 * Shipping owner:
 *   RASTAN1 $02:421E..$02:424E
 * Nested source:
 *   RASTAN1 $02:CF0A (131 packed bytes -> 146 decoded bytes)
 * Published copies:
 *   $01:0610 first, then $00:0610
 */
enum
{
    RASTAN_ANTI_PIRACY_PACKED_BYTES = 131,
    RASTAN_ANTI_PIRACY_PAYLOAD_BYTES = 146,
    RASTAN_ANTI_PIRACY_PUBLISH_ADDRESS = 0x0610,
    RASTAN_ANTI_PIRACY_PACKED_SOURCE_ADDRESS = 0xCF0A,
    RASTAN_ANTI_PIRACY_PACKED_SOURCE_BANK = 0x02,
    RASTAN_ANTI_PIRACY_MESSAGE_ADDRESS = 0x0646,
    RASTAN_ANTI_PIRACY_MESSAGE_BANK = 0x01,
    RASTAN_ANTI_PIRACY_MESSAGE_BYTES = 90,
    RASTAN_ANTI_PIRACY_FATAL_CODE = 0xDEAD,
    RASTAN_ANTI_PIRACY_SYSFAIL_SELECTOR = 0x1503
};

#define RASTAN_ANTI_PIRACY_TOOL_DISPATCHER UINT32_C(0x00E10000)
#define RASTAN_ANTI_PIRACY_PACKED_SOURCE_LONG UINT32_C(0x0002CF0A)
#define RASTAN_ANTI_PIRACY_MESSAGE_LONG \
    UINT32_C(0x00010646)

typedef struct RastanAntiPiracyPublicationPlan
{
    uint16_t c068Saved;
    uint16_t c068DuringPublication;
    uint16_t c068AfterPublication;
    uint8_t publishBank[2];
    uint32_t packedSourceLongAddress;
    uint16_t publishAddress;
    uint16_t packedBytesConsumed;
    uint16_t decodedBytesPublished;
} RastanAntiPiracyPublicationPlan;

typedef struct RastanAntiPiracyFatalPlan
{
    uint16_t fatalCode;
    uint32_t messageLongAddress;
    uint16_t sysFailSelector;
    uint32_t toolDispatcherLongAddress;
    uint8_t messageLength;
} RastanAntiPiracyFatalPlan;

/* Exact 90 encoded message bytes stored at payload $0647..$06A0. */
extern const uint8_t
    g_rastanAntiPiracyEncodedMessage[RASTAN_ANTI_PIRACY_MESSAGE_BYTES];

RastanAntiPiracyPublicationPlan
Rastan_AntiPiracyPublicationPlan(uint16_t c068);

RastanAntiPiracyFatalPlan
Rastan_AntiPiracyFatalPlan(void);

/*
 * Shipping payload decodes its Pascal string in place by incrementing each
 * encoded byte once.  The caller supplies exactly 90 output bytes.
 */
void Rastan_AntiPiracyDecodeMessage(
    uint8_t out[RASTAN_ANTI_PIRACY_MESSAGE_BYTES]);

/*
 * Execute the retail $02:421E publication against caller-owned memory.
 * The same packed stream is prefix-decoded twice: bank 1 first, then bank 0.
 * C068 is restored on every return path.
 */
bool Rastan_AntiPiracyPublish(
    uint16_t *c068,
    const uint8_t *packedSource,
    size_t packedSourceSize,
    uint8_t *bank1Destination,
    size_t bank1Capacity,
    uint8_t *bank0Destination,
    size_t bank0Capacity);

#endif
