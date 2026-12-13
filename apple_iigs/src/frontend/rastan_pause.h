/*
 CeimGS - Game pause interface

 Types and declarations for game pause.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PAUSE_H
#define RASTAN_PAUSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rastan_sfx_service.h"

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_PAUSE_REJOIN_PC = 0x02D8,
    RASTAN_PAUSE_WAIT_TICKS = 0x001E,
    RASTAN_PAUSE_SCREEN_START = 0x5880,
    RASTAN_PAUSE_SCREEN_BYTES = 0x0C80,
    RASTAN_PAUSE_SCREEN_ROWS = 20,
    RASTAN_PAUSE_SCREEN_ROW_BYTES = 32,
    RASTAN_PAUSE_SCREEN_STRIDE = 0x00A0,
    RASTAN_PAUSE_ART_ROW_BYTES = 0x0040,
    RASTAN_PAUSE_ART_OR_BYTES = 0x0020,
    RASTAN_PAUSE_DOC_FIRST_REG = 0xA0,
    RASTAN_PAUSE_DOC_LAST_REG = 0xBF,
    RASTAN_PAUSE_DOC_REG_COUNT = 32,
    RASTAN_PAUSE_DOC_STOP_VALUE = 0x01,
    RASTAN_PAUSE_DOC_SNAPSHOT_PASSES = 2
};

typedef uint8_t (*RastanPauseDocReadFn)(uint8_t reg, void *user);
typedef void (*RastanPauseDocWriteFn)(uint8_t reg, uint8_t value, void *user);
typedef void (*RastanPauseDocAccessFn)(uint16_t accessControlWord, void *user);
typedef bool (*RastanPauseWaitBodyFn)(uint16_t timeout, void *user);

typedef struct RastanPauseState
{
    uint8_t savedScreen[RASTAN_PAUSE_SCREEN_BYTES];
    uint8_t savedDocControl[RASTAN_PAUSE_DOC_REG_COUNT];
} RastanPauseState;

typedef struct RastanPauseIo
{
    uint8_t *screenBankE1;            /* 64 KiB bank-E1 host mirror */
    size_t screenBankE1Size;
    const uint8_t *artDecoded;        /* decoded RASTAN/ART, offset 0 == $E0:7D00 */
    size_t artDecodedSize;
    uint16_t *c035Word;
    uint16_t *c068Word;
    uint16_t docAccessControlWord;    /* released $E1:00CA value */
    RastanPauseDocAccessFn docAccess;
    RastanPauseDocReadFn docRead;
    RastanPauseDocWriteFn docWrite;
    RastanPauseWaitBodyFn waitBody; /* Pass82 $1EB0 no-prime body contract */
    RastanSfxState *sharedSfxState;
    void *user;
    size_t maxHalfCycles;             /* 0 = retail-unbounded; host safety otherwise */
} RastanPauseIo;

typedef struct RastanPauseResult
{
    uint16_t rejoinPc;
    size_t visibleDrawCount;
    size_t screenRestoreCount;
    size_t waitBodyCount;
    size_t docReadCount;
    size_t docWriteCount;
    bool resumedFromVisibleHalf;
} RastanPauseResult;

typedef enum RastanPauseStatus
{
    RASTAN_PAUSE_OK = 0,
    RASTAN_PAUSE_BAD_ARGUMENT,
    RASTAN_PAUSE_MISSING_IO,
    RASTAN_PAUSE_HOST_LIMIT
} RastanPauseStatus;

/* Reuse the released ART mask/OR overlay without entering its blocking wait. */
bool Rastan_PauseOverlay(uint8_t *screen, size_t screenSize, const uint8_t *art, size_t artSize);

RastanPauseStatus Rastan_PauseExecute(
    RastanPauseState *state,
    const RastanPauseIo *io,
    RastanPauseResult *resultOut);

#ifdef __cplusplus
}
#endif

#endif

