/*
 CeimGS - Title screen presentation

 Prepare the original title display from game resources.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_title_presenter.h"

#include <string.h>

#include "rastan_lzw.h"

RastanTitlePresenterStatus Rastan_TitlePresent06E9(
    uint16_t *c035,
    const RastanTitlePresenterBinding *binding)
{
    uint16_t savedC035;
    uint16_t savedC068;
    size_t decodedSize = 0u;
    size_t srcUsed = 0u;
    RastanLzwStatus lzwStatus;
    RastanTitlePresenterStatus result = RAST_TITLE_PRESENTER_OK;

    if (c035 == 0 || binding == 0 || binding->c068 == 0 ||
        binding->titlePacked == 0 || binding->shadowPage == 0 ||
        binding->visiblePage == 0 ||
        binding->shadowPageBytes < RAST_TITLE_PAGE_BYTES ||
        binding->visiblePageBytes < RAST_TITLE_PAGE_BYTES)
        return RAST_TITLE_PRESENTER_BAD_ARGUMENT;

    savedC068 = *binding->c068;
    savedC035 = *c035;

    /* $06E9: temporary C068/C035 masks. */
    *binding->c068 = (uint16_t)(savedC068 & 0xFFCFu);
    *c035 = (uint16_t)(savedC035 & 0xFFE7u);

    /* Pass66 $2933: clear $01:9D00..$01:9FFF before decode. */
    memset(binding->shadowPage + RAST_TITLE_SHR_TAIL_OFFSET,
           0,
           RAST_TITLE_SHR_TAIL_BYTES);

    /* Retail reloads saved C035 and publishes saved|$0018 during decode/copy. */
    *c035 = (uint16_t)(savedC035 | 0x0018u);

    lzwStatus = Rastan_LzwDecodePrefix(
        binding->titlePacked,
        binding->titlePackedAvailableBytes,
        binding->shadowPage,
        RAST_TITLE_PAGE_BYTES,
        &decodedSize,
        &srcUsed);
    (void)srcUsed;

    if (lzwStatus != RAST_LZW_OK)
        result = RAST_TITLE_PRESENTER_DECODE_FAILED;
    else if (decodedSize != RAST_TITLE_PAGE_BYTES)
        result = RAST_TITLE_PRESENTER_BAD_DECODE_SIZE;
    else
        memcpy(binding->visiblePage,
               binding->shadowPage,
               RAST_TITLE_PAGE_BYTES);

    /* Exact stack-order restoration is externally equivalent to these stores. */
    *c035 = savedC035;
    *binding->c068 = savedC068;
    return result;
}
