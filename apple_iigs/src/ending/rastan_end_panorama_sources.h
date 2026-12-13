/*
 CeimGS - Ending panorama sources interface

 Types and declarations for ending panorama sources.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_END_PANORAMA_SOURCES_H
#define RASTAN_END_PANORAMA_SOURCES_H

#include <stddef.h>
#include <stdint.h>

/* Retail END overlay helper $0F:0157.
   ENDPIC is the already-decoded $0E payload.  The commercial routine builds
   $C000 bytes in bank $04, copies that block to bank $05, then applies the
   shipped four-pass ROR transform to bank $05.  bank05 must expose 64 KiB
   because the first shipped carry-seed read is $05:C17F. */
int Rastan_EndBuildPanoramaSources(const uint8_t *endpic,
                                        size_t endpicSize,
                                        uint8_t *bank04,
                                        size_t bank04Size,
                                        uint8_t *bank05,
                                        size_t bank05Size);

#endif
