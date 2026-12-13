/*
 CeimGS - DOC volume interface

 Signed Q8 gain lookup for oscillator volume registers.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_DOC_VOLUME_H
#define CEIMGS_DOC_VOLUME_H

#include <stdint.h>

/* Signed oscillator gain in Q8 register units; 255 maps to 255*256. */
int32_t CeimGS_DocVolumeQ8(uint8_t volume);

#endif
