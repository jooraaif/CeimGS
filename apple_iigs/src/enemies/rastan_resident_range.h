/*
 CeimGS - Resident actor range comparisons

 Shared coordinate distance and range comparison helpers.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RESIDENT_RANGE_H
#define RASTAN_RESIDENT_RANGE_H

#include <stdint.h>

/* Original SEC/SBC + BCS absolute coordinate distance, e.g. $B600. */
static inline uint16_t Rastan_UnsignedCoordinateDistance(int16_t a, int16_t b)
{
    const uint16_t ua = (uint16_t)a, ub = (uint16_t)b;
    return ua >= ub ? (uint16_t)(ua - ub) : (uint16_t)(ub - ua);
}

/* Original SEC/SBC + BPL modular attack distance, e.g. $B400. */
static inline uint16_t Rastan_ModularAttackDistance(int16_t a, int16_t b)
{
    const uint16_t d = (uint16_t)((uint16_t)a - (uint16_t)b);
    return (d & 0x8000u) != 0u ? (uint16_t)(0u - d) : d;
}

#endif
