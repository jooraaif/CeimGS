/*
 CeimGS - Frontend page clearing interface

 Types and declarations for frontend page clearing.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_FRONTEND_PAGE_CLEAR_H
#define RASTAN_FRONTEND_PAGE_CLEAR_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_FRONTEND_PALETTE_CLEAR_START = 0x019E20,
    RASTAN_FRONTEND_PALETTE_CLEAR_BYTES = 32,
    RASTAN_FRONTEND_PAGE_CLEAR_START = 0x012F00,
    RASTAN_FRONTEND_PAGE_CLEAR_BYTES = 28160,
    RASTAN_FRONTEND_PRESERVED_START = 0x012000,
    RASTAN_FRONTEND_PRESERVED_BYTES = 3840
};

typedef void (*RastanFrontendWrite8Fn)(uint32_t address24, uint8_t value, void *user);

/* Exact $296C 32-byte bank-$01 palette-block clear. */
int Rastan_FrontendPaletteClear296C(RastanFrontendWrite8Fn write8, void *user);

/* Exact $297B behavior: $296C then clear $01:2F00..$01:9CFF. */
int Rastan_FrontendPageClear297B(RastanFrontendWrite8Fn write8, void *user);

#ifdef __cplusplus
}
#endif

#endif
