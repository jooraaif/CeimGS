/*
 CeimGS - Ending credits

 Reconstruct credit text presentation and scrolling state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_end_credits.h"
#include <string.h>

static const RastanEndCreditLine kLines[RASTAN_END_CREDIT_LINE_COUNT] = {
    {0x0000,0x0000,""},
    {0x0000,0x0000,""},
    {0x0000,0x0000,""},
    {0x0000,0x0000,""},
    {0x0000,0x0000,""},
    {0x0000,0x0000,""},
    {0x0042,0x05C6,"CREDITS"},
    {0x0000,0x0000,""},
    {0x0006,0x05CE,"APPLE IIGS VERSION BY NOVALOGIC, INC."},
    {0x001E,0x05F4,"PROGRAMMED BY JOHN BROOKS"},
    {0x0000,0x0000,""},
    {0x000A,0x060E,"APPLE IIGS ART    RUSS WOLVEK"},
    {0x0052,0x063A,"JOHN BROOKS"},
    {0x0052,0x062C,"MATT CRYSDALE"},
    {0x0052,0x0646,"DAVID SEEHOLZER"},
    {0x0000,0x0000,""},
    {0x001A,0x0656,"ARCADE ART    NENKO NISHIMURA"},
    {0x0052,0x0674,"TAIRA SANUKI"},
    {0x0052,0x0681,"SEIJI KAWAKAMI"},
    {0x0052,0x0690,"GENZOU KURIKI"},
    {0x0000,0x0000,""},
    {0x0026,0x069E,"TESTING    ANTHONY GURR"},
    {0x0052,0x06B6,"RANDY STUDDARD"},
    {0x0052,0x06C5,"BRIAN TANEY"},
    {0x0052,0x06D1,"JAMES POLLOCK"},
    {0x0052,0x06DF,"GERRY HUMPHREY"},
    {0x0000,0x0000,""},
    {0x002E,0x06EE,"MUSIC    MASAHIKO TAKAKI"},
    {0x0000,0x0000,""},
    {0x0006,0x0707,"PROJECT MANAGEMENT HARALD SEELEY"},
    {0x0052,0x0646,"DAVID SEEHOLZER"},
    {0x0000,0x0000,""},
    {0x000A,0x0728,"SPECIAL THANKS TO TONY GONZALEZ"},
    {0x0000,0x0000,""},
    {0x000C,0x0748,"COPYRIGHT 1990 TAITO AMERICA CORP."}
};

const RastanEndCreditLine *Rastan_EndCreditLines(void)
{
    return kLines;
}

static void add_op(RastanEndCreditsPlan *p, uint8_t kind, uint16_t index,
                   uint16_t address, uint16_t string_offset, uint16_t clip_y)
{
    RastanEndCreditOp *op;
    if (p->op_count >= RASTAN_END_CREDIT_MAX_OPS)
        return;
    op = &p->ops[p->op_count++];
    op->kind = kind;
    op->line_index = index;
    op->address = address;
    op->string_offset = string_offset;
    op->clip_y = clip_y;
}

int Rastan_BuildEndCreditsStep(uint16_t scroll_state,
                                    RastanEndCreditsPlan *out)
{
    uint16_t sub;
    uint16_t line;
    uint16_t base;
    uint16_t addr;
    uint16_t y;

    if (!out)
        return 0;
    memset(out, 0, sizeof(*out));
    out->scroll_state = scroll_state;

    sub = (uint16_t)(scroll_state & 0x000Fu);
    line = (uint16_t)((scroll_state & 0xFFF0u) >> 4);
    base = (uint16_t)(0x2000u - (uint16_t)(0x00A0u * sub));
    out->first_line_index = line;
    out->subrow = sub;
    out->base_address = base;

    /* $0F:0927: restore/erase calls are issued only for line starts in
       [$4940,$5ABF], using the same script index and horizontal offsets. */
    addr = base;
    for (uint16_t i = line; i < RASTAN_END_CREDIT_LINE_COUNT && addr < 0x5AC0u; ++i)
    {
        if (kLines[i].string_offset && addr >= 0x4940u)
            add_op(out, RASTAN_END_CREDIT_OP_RESTORE, i,
                   (uint16_t)(addr + kLines[i].x_byte),
                   kLines[i].string_offset, 0);
        addr = (uint16_t)(addr + 0x0A00u);
    }

    /* $0F:04D4: draw calls cover line starts below $4D00.  Y begins as
       (2*subrow)^$001E and advances by $20 for every 16-pixel text row. */
    addr = base;
    y = (uint16_t)(((uint16_t)(sub << 1)) ^ 0x001Eu);
    for (uint16_t i = line; i < RASTAN_END_CREDIT_LINE_COUNT && addr < 0x4D00u; ++i)
    {
        if (kLines[i].string_offset)
            add_op(out, RASTAN_END_CREDIT_OP_DRAW, i,
                   (uint16_t)(addr + kLines[i].x_byte),
                   kLines[i].string_offset, y);
        y = (uint16_t)(y + 0x0020u);
        addr = (uint16_t)(addr + 0x0A00u);
    }

    return 1;
}
