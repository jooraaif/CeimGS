/*
 CeimGS - High-score persistence

 Validate and save the native score table using host file services.
 See LEGAL.md for copyright and licensing information.
*/

#include "highscore_storage.h"

CeimGSHighScoreLoadResult CeimGS_HighScoreTryLoad(
    RastanHighScoreBlock *block, CeimGSReadResource read, void *user)
{
    uint8_t saved[RAST_HIGHSCORE_TOTAL_BYTES];
    size_t size = 0u;

    if (block == NULL || read == NULL)
        return CEIMGS_HIGHSCORE_ABSENT;

    /* ProDOS load failure passes X=0, retaining built-in scores. No host
     * default data is manufactured and no original media is modified. */
    if (!read(CEIMGS_HIGHSCORE_PATH, saved, sizeof(saved), &size, user))
        return size > sizeof(saved) ? CEIMGS_HIGHSCORE_INVALID : CEIMGS_HIGHSCORE_ABSENT;

    /* The host file is exactly $65 bytes with $60 record bytes. The raw
     * $1216 importer accepts bounded prefixes; do not import a malformed
     * host-file header as a different in-memory table or change that owner. */
    if (size != sizeof(saved) || saved[0] != 0x65u || saved[1] != 0u ||
        saved[2] != 0x60u || saved[3] != 0u ||
        !Rastan_HighScoreImport1216(block, saved, size))
        return CEIMGS_HIGHSCORE_INVALID;

    return CEIMGS_HIGHSCORE_IMPORTED;
}

int CeimGS_HighScoreSave(const RastanHighScoreBlock *block,
    CeimGSWriteHighScore write, void *user)
{
    uint8_t saved[RAST_HIGHSCORE_TOTAL_BYTES];
    size_t size;

    if (block == NULL || write == NULL)
        return 0;

    size = Rastan_HighScoreSerializeSave(block, saved, sizeof(saved));
    return size == sizeof(saved) && write(CEIMGS_HIGHSCORE_PATH, saved, size, user);
}

void CeimGS_HighScoreMarkEnhanced(RastanHighScoreBlock *block, unsigned rank)
{
    if (!block || rank >= RAST_HIGHSCORE_RANKED_COUNT)
        return;

    uint8_t *record = block->bytes + RAST_HIGHSCORE_RECORDS_OFFSET +
        rank * RAST_HIGHSCORE_RECORD_BYTES;
    const unsigned count = record[5] < RAST_HIGHSCORE_NAME_BYTES ?
        record[5] : RAST_HIGHSCORE_NAME_BYTES - 1u;

    if (count && record[5] <= RAST_HIGHSCORE_NAME_BYTES &&
        record[6u + record[5] - 1u] == CEIMGS_HIGHSCORE_ENHANCED_MARK)
        return;

    record[6u + count] = CEIMGS_HIGHSCORE_ENHANCED_MARK;
    record[5] = (uint8_t)(count + 1u);
}
