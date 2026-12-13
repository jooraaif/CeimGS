/*
 CeimGS - Throne scene rendering interface

 Types and declarations for throne scene rendering.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_THRONE_BLIT_H
#define RASTAN_THRONE_BLIT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_THRONE_ROWS = 112,
    RASTAN_THRONE_ROW_BYTES = 47,
    RASTAN_THRONE_SOURCE_BYTES = 5264,
    RASTAN_SHR_ROW_BYTES = 160,
    RASTAN_SHR_ROWS = 200,
    RASTAN_THRONE_SOURCE = 0x00E04400,
    RASTAN_THRONE_DEST_BANK = 0x00010000
};

typedef struct RastanThroneSpan
{
    uint32_t source;
    uint32_t destination;
    uint16_t bytes;
} RastanThroneSpan;

typedef struct RastanThronePlan
{
    uint16_t xByteOffset;
    uint16_t yRow;
    uint16_t firstScreenRow;
    uint16_t lastScreenRow;
    uint16_t rowCount;
    uint16_t rowBytes;
    uint16_t destinationStride;
    uint32_t sourceStart;
    uint32_t sourceEnd;
    RastanThroneSpan spans[RASTAN_THRONE_ROWS];
} RastanThronePlan;

/* Final $02:0B0B THRONE transfer plan. Returns 1 on a retail-valid screen placement. */
int Rastan_BuildThroneBlit(uint16_t xByteOffset,
                               uint16_t yRow,
                               RastanThronePlan *plan);

/* Resident $02:1634 SHR scanline-address table formula. */
uint16_t Rastan_ShrLineAddress(uint16_t row);

#ifdef __cplusplus
}
#endif

#endif
