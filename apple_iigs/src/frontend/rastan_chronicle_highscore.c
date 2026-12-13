/*
 CeimGS - Chronicle and high-score presentation

 Reconstruct presentation of the original chronicle and high-score scenes.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_chronicle_highscore.h"

#include <string.h>

static const RastanChronicleStaticLine kStaticLines[RASTAN_CHRONICLE_STATIC_COUNT] = {
    {0x10ECu, 0x001Cu, 0x0028u, 0xFFFFu, "THIS CHRONICLE, AS RECORDED"},
    {0x1107u, 0x0014u, 0x0038u, 0xFFFFu, "BY THE KING'S SCRIBE, ATTESTS TO"},
    {0x1129u, 0x0014u, 0x0048u, 0xFFFFu, "THE HONOR OF THOSE WHO DARED!"},
    {0x1147u, 0x0044u, 0x0060u, 0xFFFFu, "BEST 5"},
    {0x114Eu, 0x001Eu, 0x0070u, 0x8888u, "RANK   SCORE  ROUND  NAME"}
};

static const char *const kRoundLabels[13] = {
    " 1 ", " 1 ", " 1 ",
    " 2 ", " 2 ", " 2 ",
    " 3 ", " 3 ", " 3 ",
    " 4 ", " 4 ", " 4 ",
    "ALL"
};

static const char *const kOrdinals[RASTAN_CHRONICLE_ROW_COUNT] = {
    "1ST   ", "2ND   ", "3RD   ", "4TH   ", "5TH   "
};

const RastanChronicleStaticLine *Rastan_ChronicleStaticLines(size_t *count)
{
    if (count != NULL)
    {
        *count = RASTAN_CHRONICLE_STATIC_COUNT;
    }
    return kStaticLines;
}

const char *Rastan_ChronicleRoundLabel(uint8_t sectionIndex)
{
    if (sectionIndex > 12u)
    {
        return NULL;
    }
    return kRoundLabels[sectionIndex];
}

int Rastan_ChronicleBuildRows(const RastanHighScoreBlock *block,
                                   RastanChronicleRow rows[RASTAN_CHRONICLE_ROW_COUNT])
{
    unsigned rank;

    if (block == NULL || rows == NULL)
    {
        return 0;
    }

    for (rank = 0; rank < RASTAN_CHRONICLE_ROW_COUNT; ++rank)
    {
        RastanHighScoreEntryView entry;
        const char *roundLabel;
        size_t copyLength;

        if (!Rastan_HighScoreReadEntry(block, rank, &entry))
        {
            return 0;
        }
        roundLabel = Rastan_ChronicleRoundLabel(entry.sectionIndex);
        if (roundLabel == NULL)
        {
            return 0;
        }

        memset(&rows[rank], 0, sizeof(rows[rank]));
        rows[rank].rankIndex = (uint8_t)rank;
        rows[rank].y = (uint16_t)(RASTAN_CHRONICLE_ROW_Y0 +
                                  rank * RASTAN_CHRONICLE_ROW_Y_STEP);
        memcpy(rows[rank].ordinal, kOrdinals[rank], 7u);
        rows[rank].storedScoreLow = (uint16_t)(entry.score & 0xFFFFu);
        rows[rank].displayedScore = (uint32_t)rows[rank].storedScoreLow * 100u;
        rows[rank].sectionIndex = entry.sectionIndex;
        memcpy(rows[rank].roundLabel, roundLabel, 4u);
        rows[rank].namePascalPointer = (uint16_t)(0xD1C9u + rank * 0x10u);
        rows[rank].nameLength = entry.nameLength;
        copyLength = entry.nameLength;
        if (copyLength > RASTAN_HIGHSCORE_NAME_BYTES)
        {
            copyLength = RASTAN_HIGHSCORE_NAME_BYTES;
        }
        for (size_t i = 0; i < copyLength; ++i)
        {
            rows[rank].name[i] = (char)(entry.name[i] & 0x7Fu);
        }
        rows[rank].name[copyLength] = '\0';
    }

    return 1;
}
