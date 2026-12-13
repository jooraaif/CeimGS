/*
 CeimGS - Ending shape presentation interface

 Types and declarations for ending shape presentation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_END_SHAPES_H
#define RASTAN_END_SHAPES_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { RASTAN_END_SHAPE_MAX_CALLS = 2 };
typedef struct RastanEndShapeCall
{
    uint16_t token;
    uint16_t selector_y;
} RastanEndShapeCall;
typedef struct RastanEndShapePlan
{
    uint16_t input_state;
    uint16_t next_state;
    uint16_t call_count;
    RastanEndShapeCall calls[RASTAN_END_SHAPE_MAX_CALLS];
} RastanEndShapePlan;

int Rastan_BuildEndShapeA(uint16_t token_base, uint16_t state,
                               RastanEndShapePlan *out);
int Rastan_BuildEndShapeB(uint16_t token_base, uint16_t state,
                               RastanEndShapePlan *out);
int Rastan_BuildEndShapeSingle(uint16_t token_base, uint16_t token_delta,
                                    RastanEndShapePlan *out);
int Rastan_BuildEndShapeTerminalPair(uint16_t token_base,
                                          RastanEndShapePlan *out);
#ifdef __cplusplus
}
#endif
#endif
