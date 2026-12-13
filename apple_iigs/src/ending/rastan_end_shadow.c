/*
 CeimGS - Ending shadow rendering

 Reconstruct the original ending sequence shadow effect.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_end_shadow.h"

#include <string.h>

enum
{
    RASTAN_END_SHR_VISIBLE_START = 0x2000,
    RASTAN_END_SHR_PARTIAL_START = 0x4D00,
    RASTAN_END_SHR_VISIBLE_END_EXCLUSIVE = 0x9D00,
    RASTAN_END_SHR_PAGE_BYTES = 0x0100,
    RASTAN_END_SHR_BURST_PAGES = 5
};

static void publish_range(
    uint8_t bank00[0x10000],
    uint8_t bankE1[0x10000],
    uint16_t start)
{
    uint32_t page = start;

    while (page < RASTAN_END_SHR_VISIBLE_END_EXCLUSIVE)
    {
        unsigned burst;
        for (burst = 0;
             burst < RASTAN_END_SHR_BURST_PAGES &&
             page < RASTAN_END_SHR_VISIBLE_END_EXCLUSIVE;
             ++burst, page += RASTAN_END_SHR_PAGE_BYTES) {
            /*
             * Retail uses PEI self-writes in bank $00 while SHR shadowing is
             * enabled.  The portable semantic effect is publication of the
             * same bytes into visible/shadowed bank $E1.
             */
            memcpy(bankE1 + page, bank00 + page, RASTAN_END_SHR_PAGE_BYTES);
        }
    }
}

void Rastan_EndPublishFullShr(
    uint8_t bank00[0x10000],
    uint8_t bankE1[0x10000],
    uint16_t *c035)
{
    *c035 &= 0xFFE7u;
    publish_range(bank00, bankE1, RASTAN_END_SHR_VISIBLE_START);
    *c035 |= 0x0018u;
}

void Rastan_EndPublishLowerShr(
    uint8_t bank00[0x10000],
    uint8_t bankE1[0x10000],
    uint16_t *c035)
{
    *c035 &= 0xFFE7u;
    publish_range(bank00, bankE1, RASTAN_END_SHR_PARTIAL_START);
    *c035 |= 0x0018u;
}

unsigned Rastan_EndFullShrBurstCount(void)
{
    return (RASTAN_END_SHR_VISIBLE_END_EXCLUSIVE -
            RASTAN_END_SHR_VISIBLE_START) /
           (RASTAN_END_SHR_PAGE_BYTES * RASTAN_END_SHR_BURST_PAGES);
}

unsigned Rastan_EndLowerShrBurstCount(void)
{
    return (RASTAN_END_SHR_VISIBLE_END_EXCLUSIVE -
            RASTAN_END_SHR_PARTIAL_START) /
           (RASTAN_END_SHR_PAGE_BYTES * RASTAN_END_SHR_BURST_PAGES);
}
