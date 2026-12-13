/*
 CeimGS - Stage exit setpieces

 Reconstruct native exit-related objects and progression interactions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_exit_setpieces.h"

const RastanFixedShapePlacement g_rastanExitR1A[3] = {
    {0x0408,0x0FD0,0x00C0},
    {0x0409,0x0FF0,0x00E0},
    {0x0409,0x0FF0,0x0100}
};

const RastanFixedShapePlacement g_rastanExitR2A[9] = {
    {0x0E10,0x0FD0,0x00E0},
    {0x0E11,0x0FD0,0x0100},
    {0x0E11,0x0FD0,0x0120},
    {0x0E12,0x0FE0,0x00E0},
    {0x0E12,0x0FE0,0x0100},
    {0x0E12,0x0FE0,0x0120},
    {0x0E12,0x0FF0,0x00E0},
    {0x0E12,0x0FF0,0x0100},
    {0x0E12,0x0FF0,0x0120}
};

const RastanFixedShapePlacement g_rastanExitR3A[9] = {
    {0x121E,0x0FD0,0x00C0},
    {0x121F,0x0FD0,0x00E0},
    {0x121F,0x0FD0,0x0100},
    {0x1220,0x0FE0,0x00C0},
    {0x1220,0x0FE0,0x00E0},
    {0x1220,0x0FE0,0x0100},
    {0x1220,0x0FF0,0x00C0},
    {0x1220,0x0FF0,0x00E0},
    {0x1220,0x0FF0,0x0100}
};

const RastanFixedShapePlacement g_rastanExitR1C[6] = {
    {0x0515,0x0310,0x0240}, {0x0516,0x0320,0x0240},
    {0x0515,0x0310,0x0260}, {0x0517,0x0320,0x0260},
    {0x0515,0x0310,0x0280}, {0x0517,0x0320,0x0280}
};

const RastanFixedShapePlacement g_rastanExitR2C[6] = {
    {0x0C14,0x0310,0x0240}, {0x0C15,0x0320,0x0240},
    {0x0C14,0x0310,0x0260}, {0x0C16,0x0320,0x0260},
    {0x0C14,0x0310,0x0280}, {0x0C16,0x0320,0x0280}
};

const RastanFixedShapePlacement g_rastanExitR3C[6] = {
    {0x140D,0x0210,0x0040}, {0x140E,0x0220,0x0040},
    {0x140D,0x0210,0x0060}, {0x140F,0x0220,0x0060},
    {0x140D,0x0210,0x0080}, {0x140F,0x0220,0x0080}
};

const RastanFixedShapePlacement g_rastanExitR4A[6] = {
    {0x151A,0x0FA0,0x0180}, {0x151B,0x0FB0,0x0180},
    {0x151A,0x0FA0,0x01A0}, {0x151B,0x0FB0,0x01A0},
    {0x151A,0x0FA0,0x01C0}, {0x151B,0x0FC0,0x01C0}
};

const RastanFixedShapePlacement g_rastanExitR4B[3] = {
    {0x1712,0x04F0,0x0340},
    {0x1712,0x04F0,0x0360},
    {0x1712,0x04F0,0x0380}
};

const RastanFixedShapePlacement *Rastan_ExitSetpiecePlacements(
    uint16_t dcbType, size_t *countOut)
{
    const RastanFixedShapePlacement *p = 0;
    size_t n = 0;

    switch (dcbType)
    {
    case RAST_EXIT_R1A_TYPE:
        p = g_rastanExitR1A; n = 3; break;
    case RAST_EXIT_R2A_TYPE:
        p = g_rastanExitR2A; n = 9; break;
    case RAST_EXIT_R3A_TYPE:
        p = g_rastanExitR3A; n = 9; break;
    case RAST_EXIT_R1C_TYPE:
        p = g_rastanExitR1C; n = 6; break;
    case RAST_EXIT_R2C_TYPE:
        p = g_rastanExitR2C; n = 6; break;
    case RAST_EXIT_R3C_TYPE:
        p = g_rastanExitR3C; n = 6; break;
    case RAST_EXIT_R4A_TYPE:
        p = g_rastanExitR4A; n = 6; break;
    case RAST_EXIT_R4B_TYPE:
        p = g_rastanExitR4B; n = 3; break;
    default:
        break;
    }

    if (countOut != 0)
        *countOut = n;
    return p;
}

size_t Rastan_ExitSetpieceRender(
    uint16_t dcbType, RastanExitDrawFn draw, void *user)
{
    size_t count = 0;
    const RastanFixedShapePlacement *p =
        Rastan_ExitSetpiecePlacements(dcbType, &count);

    if (p == 0 || draw == 0)
        return 0;

    for (size_t i = 0; i < count; ++i)
        draw(p[i].shape, p[i].x, p[i].y, user);

    return count;
}

/*
 * Shipping handler equivalence
 * ----------------------------
 *
 *   $36 -> $716D  : three direct draws
 *   $4A -> $76E6  : table loop, 9 entries, shape $FFFF terminator
 *   $66 -> $7C21  : table loop, 9 entries, shape $FFFF terminator
 *   $6E -> $7F46  : table loop, 6 entries, shape $FFFF terminator
 *   $70 -> $7FAB  : table loop, 6 entries, shape $FFFF terminator
 *   $72 -> $8023  : table loop, 6 entries, shape $FFFF terminator
 *   $74 -> $809E  : table loop, 6 entries, shape $FFFF terminator
 *   $80 -> $81E1  : table loop, 3 entries, shape $FFFF terminator
 *
 * These DCB handlers contain no state progression and no $3FC1/damage path.
 * Nearby player-X progression helpers are intentionally not folded into this
 * renderer API.
 */
