/*
 CeimGS - Ending credits interface

 Types and declarations for ending credits.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_END_CREDITS_H
#define RASTAN_END_CREDITS_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_END_CREDIT_LINE_COUNT = 35,
    RASTAN_END_CREDIT_MAX_OPS = 8,
    RASTAN_END_CREDIT_OP_RESTORE = 1,
    RASTAN_END_CREDIT_OP_DRAW = 2
};

typedef struct RastanEndCreditLine
{
    uint16_t x_byte;
    uint16_t string_offset;
    const char *text;
} RastanEndCreditLine;

typedef struct RastanEndCreditOp
{
    uint8_t kind;
    uint16_t line_index;
    uint16_t address;
    uint16_t string_offset;
    uint16_t clip_y;
} RastanEndCreditOp;

typedef struct RastanEndCreditsPlan
{
    uint16_t scroll_state;
    uint16_t first_line_index;
    uint16_t subrow;
    uint16_t base_address;
    uint16_t op_count;
    RastanEndCreditOp ops[RASTAN_END_CREDIT_MAX_OPS];
} RastanEndCreditsPlan;

const RastanEndCreditLine *Rastan_EndCreditLines(void);
int Rastan_BuildEndCreditsStep(uint16_t scroll_state,
                                    RastanEndCreditsPlan *out);
#ifdef __cplusplus
}
#endif
#endif
