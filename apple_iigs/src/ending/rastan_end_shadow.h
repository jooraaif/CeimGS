/*
 CeimGS - Ending shadow rendering interface

 Types and declarations for ending shadow rendering.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_END_SHADOW_H
#define RASTAN_END_SHADOW_H

#include <stdint.h>

/*
 * Final Disk-B END overlay, bank $0F:
 *   $0375 full visible SHR shadow publication
 *   $0387 lower-region publication (rows 72..199)
 *
 * The shipping implementation performs bank-$00 self-writes with SHR
 * shadowing enabled.  The portable API models their observable publication
 * into bank $E1.
 */
void Rastan_EndPublishFullShr(
    uint8_t bank00[0x10000],
    uint8_t bankE1[0x10000],
    uint16_t *c035);

void Rastan_EndPublishLowerShr(
    uint8_t bank00[0x10000],
    uint8_t bankE1[0x10000],
    uint16_t *c035);

unsigned Rastan_EndFullShrBurstCount(void);
unsigned Rastan_EndLowerShrBurstCount(void);

#endif
