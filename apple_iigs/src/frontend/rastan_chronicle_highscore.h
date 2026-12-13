/*
 CeimGS - Chronicle and high-score presentation interface

 Types and declarations for chronicle and high-score presentation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CHRONICLE_HIGHSCORE_H
#define RASTAN_CHRONICLE_HIGHSCORE_H

#include "rastan_highscore.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_CHRONICLE_PC = 0x1070,
    RASTAN_CHRONICLE_ROW_HELPER = 0x1168,
    RASTAN_CHRONICLE_CLEAR_297B = 0x297B,
    RASTAN_CHRONICLE_TEXT_CFBB = 0xCFBB,
    RASTAN_CHRONICLE_SCORE_FORMAT_D07D = 0xD07D,
    RASTAN_CHRONICLE_NUMBER_CFC0 = 0xCFC0,
    RASTAN_CHRONICLE_STATIC_COUNT = 5,
    RASTAN_CHRONICLE_ROW_COUNT = 5,
    RASTAN_CHRONICLE_ROW_X = 0x001E,
    RASTAN_CHRONICLE_ROW_Y0 = 0x0080,
    RASTAN_CHRONICLE_ROW_Y_STEP = 0x0010,
    RASTAN_CHRONICLE_ROW_STYLE = 0xFFFF,
    RASTAN_CHRONICLE_SCORE_WIDTH = 5,
    RASTAN_CHRONICLE_ORDINAL_TEMPLATE = 0x11DC,
    RASTAN_CHRONICLE_SCORE_ROUND_TEMPLATE = 0x11E3,
    RASTAN_CHRONICLE_ROUND_POINTER_TABLE = 0x11ED,
    RASTAN_CHRONICLE_PALETTE_SOURCE = 0x000206A9,
    RASTAN_CHRONICLE_PALETTE_DESTINATION = 0x00019E20,
    RASTAN_CHRONICLE_PALETTE_BYTES = 32
};

typedef struct RastanChronicleStaticLine
{
    uint16_t pointer;
    uint16_t x;
    uint16_t y;
    uint16_t style;
    const char *text;
} RastanChronicleStaticLine;

typedef struct RastanChronicleRow
{
    uint8_t rankIndex;
    uint16_t y;
    char ordinal[7];             /* e.g. "1ST   " */
    uint16_t storedScoreLow;     /* exact $D1C5 + rank*$10 load */
    uint32_t displayedScore;     /* low-word decimal value followed by literal "00" */
    uint8_t sectionIndex;
    char roundLabel[4];          /* " 1 ", " 2 ", " 3 ", " 4 ", or "ALL" */
    uint16_t namePascalPointer;  /* $D1C9 + rank*$10 */
    uint8_t nameLength;
    char name[RASTAN_HIGHSCORE_NAME_BYTES + 1];
} RastanChronicleRow;

const RastanChronicleStaticLine *Rastan_ChronicleStaticLines(size_t *count);

/*
 * Exact released section-label table used by $1168.  0..11 map to rounds 1..4;
 * raw table index 12 maps to "ALL".  Returns NULL for values above 12 so portable
 * C does not reproduce the released out-of-table read.
 */
const char *Rastan_ChronicleRoundLabel(uint8_t sectionIndex);

/* Build the five released BEST-5 row plans directly from Pass-56 record grammar. */
int Rastan_ChronicleBuildRows(const RastanHighScoreBlock *block,
                                   RastanChronicleRow rows[RASTAN_CHRONICLE_ROW_COUNT]);

#ifdef __cplusplus
}
#endif

#endif
