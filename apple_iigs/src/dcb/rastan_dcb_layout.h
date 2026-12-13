/*
 CeimGS - Dynamic control block layout

 Native actor record fields, offsets and layout definitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCB_LAYOUT_H
#define RASTAN_DCB_LAYOUT_H

#include <stdint.h>

/*
 * Host storage for the released RASTAN1 parallel DCB lanes.
 *
 * Shipping indexes these 60-entry word arrays by an even byte offset
 * (0,2,...,118).  The host runtime keeps compact array indexes internally;
 * this structure is storage only and is not claimed to be an original
 * source-era struct.
 *
 * Lane bases in released bank $02:
 *   $2AC1 type
 *   $2B39 draw priority
 *   $2BB1 class-local HP/status lane
 *   $2C29 action1
 *   $2CA1 action2
 *   $2D19 step1
 *   $2D91 step2
 *   $2E09 face/raw direction lane
 *   $2E81 posX
 *   $2EF9 posY
 *   $2F71 auto timer
 *   $2FE9/$3061/$30D9/$3151/$31C9 xtra1..xtra5
 */
enum
{
    RASTAN_DCB_SLOTS = 60
};

typedef struct RastanDcbStore
{
    uint16_t type[RASTAN_DCB_SLOTS];
    union
    {
        uint16_t priority[RASTAN_DCB_SLOTS];
        uint16_t shapeSet[RASTAN_DCB_SLOTS]; /* compatibility spelling */
    };
    uint16_t field2BB1[RASTAN_DCB_SLOTS];
    uint16_t action1[RASTAN_DCB_SLOTS];
    uint16_t action2[RASTAN_DCB_SLOTS];
    uint16_t step1[RASTAN_DCB_SLOTS];
    uint16_t step2[RASTAN_DCB_SLOTS];
    uint16_t face[RASTAN_DCB_SLOTS];
    uint16_t posX[RASTAN_DCB_SLOTS];
    uint16_t posY[RASTAN_DCB_SLOTS];
    uint16_t autoTimer[RASTAN_DCB_SLOTS];
    uint16_t xtra1[RASTAN_DCB_SLOTS];
    uint16_t xtra2[RASTAN_DCB_SLOTS];
    uint16_t xtra3[RASTAN_DCB_SLOTS];
    uint16_t xtra4[RASTAN_DCB_SLOTS];
    uint16_t xtra5[RASTAN_DCB_SLOTS];
} RastanDcbStore;

#endif
