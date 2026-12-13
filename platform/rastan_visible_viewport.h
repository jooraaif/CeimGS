/*
 CeimGS - Visible viewport interface

 Screen buffer descriptors, validation results and publication interface.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_VISIBLE_VIEWPORT_H
#define RASTAN_VISIBLE_VIEWPORT_H

#include <stddef.h>
#include <stdint.h>

/*
 * Originally the Pass 002 / MP14 publication helper; now part of the
 * production presented player pipeline.
 *
 * The caller invokes this *after* a successful Pass156 scroll-copy and
 * *before* Pass173 RESTORE.  No gameplay mutation or I/O register emulation.
 */

typedef struct RastanVisibleViewportState
{
    const uint8_t *logicalScreen;
    size_t logicalSize;
    uint8_t *visibleBankE1;
    size_t visibleSize;
} RastanVisibleViewportState;

typedef enum RastanVisibleViewportResult
{
    RASTAN_VISIBLE_VIEWPORT_OK = 0,
    RASTAN_VISIBLE_VIEWPORT_INVALID_ARGUMENT,
    RASTAN_VISIBLE_VIEWPORT_OVERLAPPING_STORAGE
} RastanVisibleViewportResult;

/*
 * Copy only 160 rows x 128 bytes at $2F10, stride $A0.
 * Requires independent 64-KiB backing buffers; validates before any write.
 * Keeps side columns, HUD, SCBs and palettes untouched.
 * NULL/undersized/overlapping storage returns without changing memory.
 */
RastanVisibleViewportResult Rastan_VisibleViewportValidate(
    const RastanVisibleViewportState *state);

RastanVisibleViewportResult Rastan_VisibleViewportPublish(
    const RastanVisibleViewportState *state);

#endif
