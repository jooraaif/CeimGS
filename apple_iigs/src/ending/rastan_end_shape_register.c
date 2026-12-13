/*
 CeimGS - Ending shape registration

 Register the shapes required by the original ending sequence.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_end_shape_register.h"

#include <string.h>

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

int Rastan_EndRegisterShapes(const uint8_t *end_overlay,
                                  size_t end_size,
                                  uint16_t dp98,
                                  uint16_t dp9A,
                                  uint16_t token_base,
                                  RastanEndCompileShapeFn compile_shape,
                                  void *user,
                                  RastanEndShapeRegistration *out)
{
    static const uint16_t kOffsets[RASTAN_END_SHAPE_COUNT] = {
        0x1F68,0x242B,0x24F7,0x25D7,0x26B5,0x2CA9,
        0x31AA,0x378A,0x3C9B,0x44DC,0x4C45,0x5070
    };
    unsigned i;

    if (!end_overlay || !out || end_size < 0x559Au)
        return 0;

    /* $1F2E outer group table: group 1 -> pointer list $1F34, then $FFFF. */
    if (rd16(end_overlay + 0x1F2E) != 0x0001u ||
        rd16(end_overlay + 0x1F30) != 0x1F34u ||
        rd16(end_overlay + 0x1F32) != 0xFFFFu)
        return 0;

    memset(out, 0, sizeof(*out));
    out->workspace_word_98 = dp98;
    out->workspace_word_9A = dp9A;
    out->mirrored_dp04 = dp98;
    out->mirrored_dp06 = dp9A;
    out->group_id = 1u;
    out->group_table_word_offset = 2u; /* $03:FF63 + group_id*2 */
    out->initial_token_base = token_base;

    for (i = 0; i < RASTAN_END_SHAPE_COUNT; ++i)
    {
        const size_t po = 0x1F34u + (size_t)i * 4u;
        const uint16_t off = rd16(end_overlay + po);
        const uint16_t bank_word = rd16(end_overlay + po + 2u);
        const uint16_t packed = rd16(end_overlay + off);
        const size_t total = 8u + (size_t)packed;
        const size_t expected_end = (i + 1u < RASTAN_END_SHAPE_COUNT)
                                  ? (size_t)kOffsets[i + 1u]
                                  : 0x559Au;
        RastanEndShapeRecord *r = &out->records[i];

        if (bank_word != 0x000Fu || off != kOffsets[i])
            return 0;
        if ((size_t)off + total != expected_end || expected_end > end_size)
            return 0;

        r->offset = off;
        r->packed_size = packed;
        r->width_bytes = end_overlay[off + 2u];
        r->height_lines = end_overlay[off + 3u];
        r->mask_color = end_overlay[off + 4u];
        r->draw_x_bytes = (int8_t)end_overlay[off + 5u];
        r->draw_y_lines = (int8_t)end_overlay[off + 6u];
        r->flags = end_overlay[off + 7u];

        if (compile_shape &&
            !compile_shape((uint16_t)(token_base + i), end_overlay + off, total, user))
            return 0;
    }

    if (rd16(end_overlay + 0x1F64) != 0xFFFFu ||
        rd16(end_overlay + 0x1F66) != 0xFFFFu)
        return 0;

    out->final_token_base = (uint16_t)(token_base + RASTAN_END_SHAPE_COUNT);
    return 1;
}
