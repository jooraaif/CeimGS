/*
 CeimGS - Scoreboard presentation interface

 Types and declarations for scoreboard presentation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SCOREBOARD_H
#define RASTAN_SCOREBOARD_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Final-retail RASTAN1 scoreboard owner.
 *
 * Canonical resident routines:
 *   $02:1527..$1608  scoreboard initialization
 *   $02:3635..$368A  live score/high-score refresh
 *
 * The renderer-facing model deliberately preserves the released low-word
 * D07D/CFC0 presentation ABI. The high words participate in unsigned 32-bit
 * high-score comparison only; no stronger numeric display representation is
 * inferred here.
 */
enum
{
    RAST_SCOREBOARD_HEADER_Y = 0x0003,
    RAST_SCOREBOARD_ROW_Y = 0x000D,
    RAST_SCOREBOARD_P1_HEADER_X = 0x0010,
    RAST_SCOREBOARD_HIGH_HEADER_X = 0x003C,
    RAST_SCOREBOARD_P2_HEADER_X = 0x0070,
    RAST_SCOREBOARD_P1_STATIC_X = 0x0010,
    RAST_SCOREBOARD_P2_STATIC_X = 0x0070,
    RAST_SCOREBOARD_HIGH_STATIC_X = 0x0040,
    RAST_SCOREBOARD_P1_LIVE_X = 0x0014,
    RAST_SCOREBOARD_P2_LIVE_X = 0x0074,
    RAST_SCOREBOARD_HIGH_LIVE_X = 0x0044,
    RAST_SCOREBOARD_ACTIVE_STYLE = 0xFFFF,
    RAST_SCOREBOARD_INACTIVE_STYLE = 0x3333,
    RAST_SCOREBOARD_HEADER_STYLE = 0x8888,
    RAST_SCOREBOARD_HIGH_HEADER_STYLE = 0x1111,
    RAST_SCOREBOARD_SCB_WORD = 0x0101,
    RAST_SCOREBOARD_SCB_START = 0x9D18,
    RAST_SCOREBOARD_SCB_WORDS = 88,
    RAST_SCOREBOARD_DIGIT_WIDTH_ARG = 0x8005
};


typedef uint8_t (*RastanScoreboardRead8)(uint32_t address, void *user);
typedef void (*RastanScoreboardWrite8)(uint32_t address, uint8_t value, void *user);

typedef struct RastanScoreboardIo
{
    RastanScoreboardRead8 read8;
    RastanScoreboardWrite8 write8;
    void *user;
} RastanScoreboardIo;

typedef struct RastanScoreboardState
{
    uint16_t currentPlayer;   /* $2A3D: zero=P1, nonzero=P2 */

    uint16_t p1ScoreLo;       /* $2A3F */
    uint16_t p1ScoreHi;       /* $2A41 */
    uint16_t p2ScoreLo;       /* $2A43 */
    uint16_t p2ScoreHi;       /* $2A45 */

    uint16_t activeScoreLo;   /* DP $5C */
    uint16_t activeScoreHi;   /* DP $5E */
    uint16_t cachedScoreLo;   /* DP $58 */
    uint16_t cachedScoreHi;   /* DP $5A */
    uint16_t highScoreLo;     /* DP $60 */
    uint16_t highScoreHi;     /* DP $62 */
} RastanScoreboardState;

typedef struct RastanScoreboardDrawField
{
    uint16_t x;
    uint16_t y;
    uint16_t style;
    uint16_t valueWord;
    uint16_t digitWidthArg;
} RastanScoreboardDrawField;

typedef struct RastanScoreboardInitPlan
{
    uint16_t entryC035;
    uint16_t maskedC035;
    uint16_t restoredC035;
    uint16_t scbStart;
    uint16_t scbWord;
    uint16_t scbWordCount;

    uint16_t p1HeaderX;
    uint16_t highHeaderX;
    uint16_t p2HeaderX;
    uint16_t headerY;
    uint16_t p1HeaderStyle;
    uint16_t highHeaderStyle;
    uint16_t p2HeaderStyle;

    RastanScoreboardDrawField p1;
    RastanScoreboardDrawField p2;
    RastanScoreboardDrawField high;

    uint16_t cacheInvalidateLo;
    uint16_t cacheInvalidateHi;
    bool forceRefresh3635;
} RastanScoreboardInitPlan;

typedef struct RastanScoreboardRefreshResult
{
    bool activeRedraw;
    RastanScoreboardDrawField active;
    bool highScorePromoted;
    bool highScoreRedraw;
    RastanScoreboardDrawField high;
} RastanScoreboardRefreshResult;

RastanScoreboardInitPlan Rastan_BuildScoreboardInitPlan(
    const RastanScoreboardState *state,
    uint16_t entryC035);

RastanScoreboardRefreshResult Rastan_ScoreboardRefresh(
    RastanScoreboardState *state);

/*
 * Execute the complete released $02:1527 scoreboard initializer through the
 * current typed memory/text/numeric owners.  State is read from and published
 * back to the exact resident/DP addresses used by retail.
 */
bool Rastan_ScoreboardInitializeExecute(
    const RastanScoreboardIo *io);

#endif
