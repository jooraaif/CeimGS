/*
 CeimGS - Scrolling screen copy interface

 Types and declarations for scrolling screen copy.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SCROLL_COPY_H
#define RASTAN_SCROLL_COPY_H

#include <stddef.h>
#include <stdint.h>

/*
 * Portable observable replacement for the released RASTAN2 bank-$03 physical
 * scroll-copy family (Pass 156).  The host screen uses the same 64-KiB logical
 * address space already used by the Pass-146 generated-shape executor.
 */
enum
{
    RASTAN_SCROLL_COPY_SCREEN_SIZE = 0x10000,
    RASTAN_SCROLL_COPY_STRIDE = 0x00A0,
    RASTAN_SCROLL_COPY_VIEW_START = 0x2F10,
    RASTAN_SCROLL_COPY_VIEW_WIDTH = 0x0080,
    RASTAN_SCROLL_COPY_VIEW_ROWS = 160,
    /* Released $6C98/$7209 tables contain 64 size entries ($00..$3F). */
    RASTAN_SCROLL_COPY_MAX_VERTICAL = 63
};

enum
{
    RASTAN_SCROLL_TARGET_LEFT2 = 0x42D5,
    RASTAN_SCROLL_TARGET_LEFT4 = 0x4BFB,
    RASTAN_SCROLL_TARGET_RIGHT2 = 0x5527,
    RASTAN_SCROLL_TARGET_RIGHT4 = 0x5E55,
    RASTAN_SCROLL_TARGET_UP = 0x6787,
    RASTAN_SCROLL_TARGET_BLIT_DOWN = 0x6D1F,
    RASTAN_SCROLL_TARGET_DOWN_LEFT4 = 0x728F,
    RASTAN_SCROLL_TARGET_UP_LEFT4 = 0x7779,
    RASTAN_SCROLL_TARGET_DOWN_RIGHT4 = 0x7C8B,
    RASTAN_SCROLL_TARGET_UP_RIGHT4 = 0x8175,
    RASTAN_SCROLL_TARGET_DOWN_LEFT2 = 0x8687,
    RASTAN_SCROLL_TARGET_UP_LEFT2 = 0x8B6C,
    RASTAN_SCROLL_TARGET_DOWN_RIGHT2 = 0x9078,
    RASTAN_SCROLL_TARGET_UP_RIGHT2 = 0x955D
};

typedef struct RastanScrollCopyState
{
    uint8_t *screen;
    size_t screenSize;
} RastanScrollCopyState;

typedef struct RastanScrollCopyVector
{
    int16_t dxBytes;
    int16_t dyRows;
} RastanScrollCopyVector;

typedef enum RastanScrollCopyResult
{
    RASTAN_SCROLL_COPY_OK = 0,
    RASTAN_SCROLL_COPY_INVALID_ARGUMENT,
    RASTAN_SCROLL_COPY_INVALID_TARGET,
    RASTAN_SCROLL_COPY_INVALID_SIZE
} RastanScrollCopyResult;

/*
 * Resolve one released RASTAN2 target into its observable source-minus-
 * destination vector.  Vertical and diagonal targets accept the commercial
 * live size domain 1..63.  $6D1F additionally accepts size 0, the BLITSCRN
 * synchronization case, whose host logical-screen transform is identity.
 * Horizontal targets ignore size, matching the released bodies.
 */
RastanScrollCopyResult Rastan_ScrollCopyResolve(
    uint16_t target,
    uint16_t size,
    RastanScrollCopyVector *vector);

/* Execute the resolved transform in place over the released viewport. */
RastanScrollCopyResult Rastan_ScrollCopyExecute(
    RastanScrollCopyState *state,
    uint16_t target,
    uint16_t size);

#endif

