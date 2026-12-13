/*
 CeimGS - Frontend page clearing

 Reconstruct the native display page clearing operations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_frontend_page_clear.h"

int Rastan_FrontendPaletteClear296C(RastanFrontendWrite8Fn write8, void *user)
{
    uint32_t i;
    if (write8 == NULL)
        return 0;
    for (i = 0; i < RASTAN_FRONTEND_PALETTE_CLEAR_BYTES; ++i)
        write8(RASTAN_FRONTEND_PALETTE_CLEAR_START + i, 0u, user);
    return 1;
}

int Rastan_FrontendPageClear297B(RastanFrontendWrite8Fn write8, void *user)
{
    uint32_t i;
    if (!Rastan_FrontendPaletteClear296C(write8, user))
        return 0;
    for (i = 0; i < RASTAN_FRONTEND_PAGE_CLEAR_BYTES; ++i)
        write8(RASTAN_FRONTEND_PAGE_CLEAR_START + i, 0u, user);
    return 1;
}
