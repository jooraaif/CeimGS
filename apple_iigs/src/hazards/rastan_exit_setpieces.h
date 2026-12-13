/*
 CeimGS - Stage exit setpieces interface

 Types and declarations for stage exit setpieces.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_EXIT_SETPIECES_H
#define RASTAN_EXIT_SETPIECES_H

#include <stddef.h>
#include <stdint.h>

typedef struct RastanFixedShapePlacement
{
    uint16_t shape;
    uint16_t x;
    uint16_t y;
} RastanFixedShapePlacement;

enum
{
    RAST_EXIT_R1A_TYPE = 0x36,
    RAST_EXIT_R2A_TYPE = 0x4A,
    RAST_EXIT_R3A_TYPE = 0x66,
    RAST_EXIT_R1C_TYPE = 0x6E,
    RAST_EXIT_R2C_TYPE = 0x70,
    RAST_EXIT_R3C_TYPE = 0x72,
    RAST_EXIT_R4A_TYPE = 0x74,
    RAST_EXIT_R4B_TYPE = 0x80
};

extern const RastanFixedShapePlacement g_rastanExitR1A[3];
extern const RastanFixedShapePlacement g_rastanExitR2A[9];
extern const RastanFixedShapePlacement g_rastanExitR3A[9];
extern const RastanFixedShapePlacement g_rastanExitR1C[6];
extern const RastanFixedShapePlacement g_rastanExitR2C[6];
extern const RastanFixedShapePlacement g_rastanExitR3C[6];
extern const RastanFixedShapePlacement g_rastanExitR4A[6];
extern const RastanFixedShapePlacement g_rastanExitR4B[3];

typedef void (*RastanExitDrawFn)(
    uint16_t shape, uint16_t x, uint16_t y, void *user);

/* Return the exact shipping placement list for one of the eight DCB types. */
const RastanFixedShapePlacement *Rastan_ExitSetpiecePlacements(
    uint16_t dcbType, size_t *countOut);

/*
 * Executable equivalent of the eight permanent handlers:
 * enumerate the fixed table and call `draw` once per shipping entry.
 * Returns the number of entries rendered.
 */
size_t Rastan_ExitSetpieceRender(
    uint16_t dcbType, RastanExitDrawFn draw, void *user);

#endif
