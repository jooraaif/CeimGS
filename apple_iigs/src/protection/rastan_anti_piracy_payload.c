/*
 CeimGS - Original protection-related routines

 Preserved reconstruction of original protection-related behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_anti_piracy_payload.h"
#include "rastan_lzw.h"

const uint8_t
g_rastanAntiPiracyEncodedMessage[RASTAN_ANTI_PIRACY_MESSAGE_BYTES] = {
    0x0C,0x0C,0x0C,0x1F,0x1F,0x1F,0x1F,0x1F,0x1F,0x1F,
    0x1F,0x49,0x74,0x72,0x73,0x1F,0x72,0x60,0x78,0x1F,
    0x4D,0x4E,0x1F,0x73,0x6E,0x1F,0x6F,0x68,0x71,0x60,
    0x62,0x78,0x2D,0x2D,0x2D,0x0C,0x0C,0x1F,0x1F,0x1F,
    0x1F,0x1F,0x1F,0x1F,0x48,0x73,0x26,0x72,0x1F,0x6A,
    0x68,0x6B,0x6B,0x68,0x6D,0x66,0x1F,0x73,0x67,0x64,
    0x1F,0x46,0x52,0x1F,0x6C,0x60,0x71,0x6A,0x64,0x73,
    0x0C,0x0C,0x1F,0x1F,0x1F,0x1F,0x1F,0x1F,0x1F,0x1F,
    0x1F,0x1F,0x1F,0x1F,0x1F,0x1F,0x1F,0x1F,0x1F,0x1F
};

RastanAntiPiracyPublicationPlan
Rastan_AntiPiracyPublicationPlan(uint16_t c068)
{
    RastanAntiPiracyPublicationPlan plan;

    plan.c068Saved = c068;
    plan.c068DuringPublication = (uint16_t)(c068 & UINT16_C(0xFFCF));
    plan.c068AfterPublication = c068;

    /* Y=$0002 selects $45C1 first (bank 1), then Y=$0000 selects $45B9. */
    plan.publishBank[0] = 1u;
    plan.publishBank[1] = 0u;
    plan.packedSourceLongAddress = RASTAN_ANTI_PIRACY_PACKED_SOURCE_LONG;
    plan.publishAddress = RASTAN_ANTI_PIRACY_PUBLISH_ADDRESS;
    plan.packedBytesConsumed = RASTAN_ANTI_PIRACY_PACKED_BYTES;
    plan.decodedBytesPublished = RASTAN_ANTI_PIRACY_PAYLOAD_BYTES;

    return plan;
}

RastanAntiPiracyFatalPlan
Rastan_AntiPiracyFatalPlan(void)
{
    RastanAntiPiracyFatalPlan plan;

    plan.fatalCode = RASTAN_ANTI_PIRACY_FATAL_CODE;
    plan.messageLongAddress = RASTAN_ANTI_PIRACY_MESSAGE_LONG;
    plan.sysFailSelector = RASTAN_ANTI_PIRACY_SYSFAIL_SELECTOR;
    plan.toolDispatcherLongAddress = RASTAN_ANTI_PIRACY_TOOL_DISPATCHER;
    plan.messageLength = RASTAN_ANTI_PIRACY_MESSAGE_BYTES;

    return plan;
}

void Rastan_AntiPiracyDecodeMessage(
    uint8_t out[RASTAN_ANTI_PIRACY_MESSAGE_BYTES])
{
    size_t i;

    for (i = 0; i < RASTAN_ANTI_PIRACY_MESSAGE_BYTES; ++i)
        out[i] = (uint8_t)(g_rastanAntiPiracyEncodedMessage[i] + 1u);
}


bool Rastan_AntiPiracyPublish(
    uint16_t *c068,
    const uint8_t *packedSource,
    size_t packedSourceSize,
    uint8_t *bank1Destination,
    size_t bank1Capacity,
    uint8_t *bank0Destination,
    size_t bank0Capacity)
{
    uint16_t saved;
    size_t dstSize = 0u;
    size_t srcUsed = 0u;
    RastanLzwStatus st;

    if (c068 == NULL || packedSource == NULL ||
        bank1Destination == NULL || bank0Destination == NULL ||
        bank1Capacity < RASTAN_ANTI_PIRACY_PAYLOAD_BYTES ||
        bank0Capacity < RASTAN_ANTI_PIRACY_PAYLOAD_BYTES)
        return false;

    saved = *c068;
    *c068 = (uint16_t)(saved & UINT16_C(0xFFCF));

    st = Rastan_LzwDecodePrefix(
        packedSource, packedSourceSize,
        bank1Destination, bank1Capacity,
        &dstSize, &srcUsed);
    if (st != RAST_LZW_OK ||
        dstSize != RASTAN_ANTI_PIRACY_PAYLOAD_BYTES ||
        srcUsed != RASTAN_ANTI_PIRACY_PACKED_BYTES) {
        *c068 = saved;
        return false;
    }

    dstSize = 0u;
    srcUsed = 0u;
    st = Rastan_LzwDecodePrefix(
        packedSource, packedSourceSize,
        bank0Destination, bank0Capacity,
        &dstSize, &srcUsed);

    *c068 = saved;

    if (st != RAST_LZW_OK ||
        dstSize != RASTAN_ANTI_PIRACY_PAYLOAD_BYTES ||
        srcUsed != RASTAN_ANTI_PIRACY_PACKED_BYTES)
        return false;

    return true;
}
