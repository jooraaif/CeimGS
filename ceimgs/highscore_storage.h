/*
 CeimGS - High-score storage interface

 File callbacks, import results and Enhanced score marking.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_HIGHSCORE_STORAGE_H
#define CEIMGS_HIGHSCORE_STORAGE_H

#include <stddef.h>
#include <stdint.h>
#include "rastan_highscore.h"
#include "resources.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Released RASTAN.SYSTEM Pascal pathname at $00:297B. */
#define CEIMGS_HIGHSCORE_PATH "RASTAN/HIGHSCORES"
/* High-bit tilde: blank in the native glyph map, reserved by CeimGS. */
#define CEIMGS_HIGHSCORE_ENHANCED_MARK 0xFEu
void CeimGS_HighScoreMarkEnhanced(RastanHighScoreBlock *block, unsigned rank);

/* Host I/O is separate from the reconstructed game table, editor and ranking. */
typedef int (*CeimGSWriteHighScore)(const char *path,
    const uint8_t *data, size_t size, void *user);

typedef enum CeimGSHighScoreLoadResult
{
    CEIMGS_HIGHSCORE_ABSENT = 0,
    CEIMGS_HIGHSCORE_IMPORTED,
    CEIMGS_HIGHSCORE_INVALID
} CeimGSHighScoreLoadResult;

/* $00:2460 -> $00:77F0 -> $02:1216. Missing file is nonfatal.
 * Import1216 owns the XOR rule and preserves defaults on invalid input. */
CeimGSHighScoreLoadResult CeimGS_HighScoreTryLoad(
    RastanHighScoreBlock *block, CeimGSReadResource read, void *user);

/* $02:1429 -> $00:28F7. Writes the original serialized record and checksum.
 * File replacement itself belongs to the host writer. */
int CeimGS_HighScoreSave(const RastanHighScoreBlock *block,
    CeimGSWriteHighScore write, void *user);

#ifdef __cplusplus
}
#endif
#endif

