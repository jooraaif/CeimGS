/*
 CeimGS - Runtime resource map

 Describe native resource loading and logical memory placement.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_runtime_load_map.h"

/*
 * Exact initial resource loop encoded by RASTAN.SYSTEM $00:213C..$00:218D.
 * The loader stops on the zero destination word following SOUND4.
 */
const RastanBootResourceLoad g_rastanBootResourceLoads[13] = {
    { 37, 0x004A, RASTAN_LOADER_RAW, 0xE030, "RASTAN/TITLE" },
    { 38, 0x004C, RASTAN_LOADER_RAW, 0xE020, "RASTAN/BONFIRE" },
    { 39, 0x004E, RASTAN_LOADER_LZW, 0xE044, "RASTAN/THRONE" },
    { 40, 0x0050, RASTAN_LOADER_RAW, 0xE059, "RASTAN/ENDPIC1" },
    { 41, 0x0052, RASTAN_LOADER_RAW, 0xE062, "RASTAN/ENDPIC2" },
    { 42, 0x0054, RASTAN_LOADER_RAW, 0xE06B, "RASTAN/ENDPIC3" },
    { 43, 0x0056, RASTAN_LOADER_RAW, 0xE074, "RASTAN/ENDPIC4" },
    { 44, 0x0058, RASTAN_LOADER_LZW, 0xE07D, "RASTAN/ART" },
    { 45, 0x005A, RASTAN_LOADER_LZW, 0x0200, "RASTAN/RASTAN1" },
    { 46, 0x005C, RASTAN_LOADER_LZW, 0x0300, "RASTAN/RASTAN2" },
    { 47, 0x005E, RASTAN_LOADER_LZW, 0x0E00, "RASTAN/COIN" },
    { 48, 0x0060, RASTAN_LOADER_LZW, 0x0700, "RASTAN/SOUND1" },
    { 49, 0x0062, RASTAN_LOADER_LZW, 0x82D4, "RASTAN/SOUND4" }
};

const size_t g_rastanBootResourceLoadCount =
    sizeof(g_rastanBootResourceLoads) / sizeof(g_rastanBootResourceLoads[0]);

uint32_t rastanFinalDecodeBootDestination(uint16_t encodedDestination,
                                          bool *requiresRetryService)
{
    uint8_t bank = (uint8_t)(encodedDestination >> 8);
    const uint8_t page = (uint8_t)encodedDestination;
    const bool retry = (bank >= 0x80u && bank < 0xE0u);

    if (retry)
    {
        bank &= 0x7Fu;
    }
    if (requiresRetryService != NULL)
    {
        *requiresRetryService = retry;
    }

    return ((uint32_t)bank << 16) | ((uint32_t)page << 8);
}

const RastanBootResourceLoad *rastanFinalFindBootResource(uint8_t filenameIndex)
{
    size_t i;
    for (i = 0; i < g_rastanBootResourceLoadCount; ++i)
    {
        if (g_rastanBootResourceLoads[i].filenameIndex == filenameIndex)
        {
            return &g_rastanBootResourceLoads[i];
        }
    }
    return NULL;
}
