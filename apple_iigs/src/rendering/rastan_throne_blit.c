/*
 CeimGS - Throne scene rendering

 Reconstruct the native throne scene image transfer.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_throne_blit.h"

#include <string.h>

uint16_t Rastan_ShrLineAddress(uint16_t row)
{
    if (row >= RASTAN_SHR_ROWS)
        return 0u;
    return (uint16_t)(0x2000u + (uint16_t)(row * RASTAN_SHR_ROW_BYTES));
}

int Rastan_BuildThroneBlit(uint16_t xByteOffset,
                               uint16_t yRow,
                               RastanThronePlan *plan)
{
    unsigned r;
    if (plan == 0)
        return 0;
    memset(plan, 0, sizeof(*plan));
    if (yRow > (uint16_t)(RASTAN_SHR_ROWS - RASTAN_THRONE_ROWS))
        return 0;
    if ((uint32_t)xByteOffset + RASTAN_THRONE_ROW_BYTES > RASTAN_SHR_ROW_BYTES)
        return 0;

    plan->xByteOffset = xByteOffset;
    plan->yRow = yRow;
    plan->firstScreenRow = yRow;
    plan->lastScreenRow = (uint16_t)(yRow + RASTAN_THRONE_ROWS - 1u);
    plan->rowCount = RASTAN_THRONE_ROWS;
    plan->rowBytes = RASTAN_THRONE_ROW_BYTES;
    plan->destinationStride = RASTAN_SHR_ROW_BYTES;
    plan->sourceStart = RASTAN_THRONE_SOURCE;
    plan->sourceEnd = RASTAN_THRONE_SOURCE + RASTAN_THRONE_SOURCE_BYTES - 1u;

    for (r = 0; r < RASTAN_THRONE_ROWS; ++r)
    {
        uint16_t row = (uint16_t)(yRow + r);
        plan->spans[r].source = RASTAN_THRONE_SOURCE + r * RASTAN_THRONE_ROW_BYTES;
        plan->spans[r].destination = RASTAN_THRONE_DEST_BANK +
                                     Rastan_ShrLineAddress(row) + xByteOffset;
        plan->spans[r].bytes = RASTAN_THRONE_ROW_BYTES;
    }
    return 1;
}
