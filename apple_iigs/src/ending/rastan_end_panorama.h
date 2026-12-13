/*
 CeimGS - Ending panorama interface

 Types and declarations for ending panorama.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_END_PANORAMA_H
#define RASTAN_END_PANORAMA_H
#include <stdint.h>
/* Final Disk-B END overlay:
   $0F:01FA  lower 128-row panorama viewport copy
   $0F:0366  copy + decrement wrapper; negative result wraps to $00FF.
*/
int Rastan_EndPanoramaWindow(const uint8_t bank04[0x10000],
                                  const uint8_t bank05[0x10000],
                                  uint16_t state,
                                  uint8_t bank00[0x10000]);
uint16_t Rastan_EndPanoramaRetailSeed(void);
int Rastan_EndPanoramaStep(const uint8_t bank04[0x10000],
                                const uint8_t bank05[0x10000],
                                uint16_t *state,
                                uint8_t bank00[0x10000]);
#endif
