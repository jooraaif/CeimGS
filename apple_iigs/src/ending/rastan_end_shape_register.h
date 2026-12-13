/*
 CeimGS - Ending shape registration interface

 Types and declarations for ending shape registration.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_END_SHAPE_REGISTER_H
#define RASTAN_END_SHAPE_REGISTER_H

#include <stddef.h>
#include <stdint.h>

#define RASTAN_END_SHAPE_COUNT 12u

typedef struct RastanEndShapeRecord
{
    uint16_t offset;
    uint16_t packed_size;
    uint8_t width_bytes;
    uint8_t height_lines;
    uint8_t mask_color;
    int8_t draw_x_bytes;
    int8_t draw_y_lines;
    uint8_t flags;
} RastanEndShapeRecord;

typedef struct RastanEndShapeRegistration
{
    uint16_t workspace_word_98;
    uint16_t workspace_word_9A;
    uint16_t mirrored_dp04;
    uint16_t mirrored_dp06;
    uint16_t group_id;
    uint16_t group_table_word_offset;
    uint16_t initial_token_base;
    uint16_t final_token_base;
    RastanEndShapeRecord records[RASTAN_END_SHAPE_COUNT];
} RastanEndShapeRegistration;

typedef int (*RastanEndCompileShapeFn)(uint16_t token,
                                            const uint8_t *record,
                                            size_t record_bytes,
                                            void *user);

/* Retail END $0F:0E0E integration around the already-closed Pass-53 compiler.
   The callback represents JSL $03:E892; this module owns END's group/table walk,
   record list and token-base publication only. */
int Rastan_EndRegisterShapes(const uint8_t *end_overlay,
                                  size_t end_size,
                                  uint16_t dp98,
                                  uint16_t dp9A,
                                  uint16_t token_base,
                                  RastanEndCompileShapeFn compile_shape,
                                  void *user,
                                  RastanEndShapeRegistration *out);

#endif
