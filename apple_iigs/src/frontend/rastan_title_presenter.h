/*
 CeimGS - Title screen presentation interface

 Types and declarations for title screen presentation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_TITLE_PRESENTER_H
#define RASTAN_TITLE_PRESENTER_H

#include <stddef.h>
#include <stdint.h>

enum
{
    RAST_TITLE_PACKED_RETAIL_BYTES = 4975,
    RAST_TITLE_PAGE_BYTES = 0x8000,
    RAST_TITLE_SHR_TAIL_OFFSET = 0x7D00,
    RAST_TITLE_SHR_TAIL_BYTES = 0x0300
};

typedef enum RastanTitlePresenterStatus
{
    RAST_TITLE_PRESENTER_OK = 0,
    RAST_TITLE_PRESENTER_BAD_ARGUMENT,
    RAST_TITLE_PRESENTER_DECODE_FAILED,
    RAST_TITLE_PRESENTER_BAD_DECODE_SIZE
} RastanTitlePresenterStatus;

typedef struct RastanTitlePresenterBinding
{
    uint16_t *c068;
    const uint8_t *titlePacked;
    size_t titlePackedAvailableBytes;
    uint8_t *shadowPage;  /* models $01:2000..$01:9FFF */
    size_t shadowPageBytes;
    uint8_t *visiblePage; /* models $E1:2000..$E1:9FFF */
    size_t visiblePageBytes;
} RastanTitlePresenterBinding;

/* Exact caller-visible owner for released RASTAN1 $02:06E9..$073B. */
RastanTitlePresenterStatus Rastan_TitlePresent06E9(
    uint16_t *c035,
    const RastanTitlePresenterBinding *binding);

#endif
