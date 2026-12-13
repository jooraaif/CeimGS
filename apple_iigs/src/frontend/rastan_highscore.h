/*
 CeimGS - High-score table interface

 Types and declarations for high-score table.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_HIGHSCORE_H
#define RASTAN_HIGHSCORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RAST_HIGHSCORE_TOTAL_BYTES = 0x0065,
    RAST_HIGHSCORE_RECORD_BYTES = 0x0010,
    RAST_HIGHSCORE_RECORD_PAYLOAD_BYTES = 0x0060,
    RAST_HIGHSCORE_RECORD_COUNT = 6,
    RAST_HIGHSCORE_RANKED_COUNT = 5,
    RAST_HIGHSCORE_NAME_BYTES = 10,
    RAST_HIGHSCORE_RECORDS_OFFSET = 0x0004,
    RAST_HIGHSCORE_CHECKSUM_OFFSET = 0x0064,
    RAST_HIGHSCORE_FIRST_SCORE_LO_OFFSET = 0x0005,
    RAST_HIGHSCORE_FIRST_SCORE_HI_OFFSET = 0x0007
};

/* Pass56 spellings retained as exact source-compatibility aliases. */
enum
{
    RASTAN_HIGHSCORE_TOTAL_BYTES = RAST_HIGHSCORE_TOTAL_BYTES,
    RASTAN_HIGHSCORE_RECORD_BYTES = RAST_HIGHSCORE_RECORD_BYTES,
    RASTAN_HIGHSCORE_RECORD_PAYLOAD_BYTES = RAST_HIGHSCORE_RECORD_PAYLOAD_BYTES,
    RASTAN_HIGHSCORE_RECORD_COUNT = RAST_HIGHSCORE_RECORD_COUNT,
    RASTAN_HIGHSCORE_RANKED_COUNT = RAST_HIGHSCORE_RANKED_COUNT,
    RASTAN_HIGHSCORE_NAME_BYTES = RAST_HIGHSCORE_NAME_BYTES,
    RASTAN_HIGHSCORE_CHECKSUM_OFFSET = RAST_HIGHSCORE_CHECKSUM_OFFSET
};

typedef struct RastanHighScoreBlock
{
    uint8_t bytes[RAST_HIGHSCORE_TOTAL_BYTES];
} RastanHighScoreBlock;

typedef struct RastanHighScoreEntryView
{
    uint8_t sectionIndex;
    uint32_t score;
    uint8_t nameLength;
    uint8_t name[RAST_HIGHSCORE_NAME_BYTES];
} RastanHighScoreEntryView;

/* Exact final RASTAN1 bytes at $02:D1C0..$D224. */
void Rastan_HighScoreInitCommercialDefaults(RastanHighScoreBlock *block);
void Rastan_HighScoreLoadShippingDefaults(RastanHighScoreBlock *block);

uint8_t Rastan_HighScoreXor(const uint8_t *bytes, size_t byteCount);

/* Pass189 typed owner of final RASTAN1 $02:1216. */
bool Rastan_HighScoreImport1216(
    RastanHighScoreBlock *block,
    const uint8_t *sourceBytes,
    size_t sourceAvailableBytes);

/* Pass56 compatibility wrapper around the same importer. */
int Rastan_HighScoreImport(
    RastanHighScoreBlock *block,
    const uint8_t *source,
    size_t sourceBytes);

uint16_t Rastan_HighScoreFirstPlaceLo(const RastanHighScoreBlock *block);
uint16_t Rastan_HighScoreFirstPlaceHi(const RastanHighScoreBlock *block);

/*
 * Save/checksum APIs.  Pass189 uses the one-argument in-place form while the
 * original Pass56 portable API serialized into a caller buffer.  The public
 * macro preserves both historical call shapes without duplicating ownership.
 */
void Rastan_HighScorePrepareSaveInPlace(RastanHighScoreBlock *block);
size_t Rastan_HighScoreSerializeSave(
    const RastanHighScoreBlock *block,
    uint8_t *destination,
    size_t destinationBytes);

#define RASTAN_HIGHSCORE_SAVE_SELECT(_1,_2,_3,NAME,...) NAME
#define Rastan_HighScorePrepareSave(...) \
    RASTAN_HIGHSCORE_SAVE_SELECT(__VA_ARGS__, \
        Rastan_HighScoreSerializeSave, \
        Rastan_HighScorePrepareSave_REQUIRES_1_OR_3_ARGUMENTS, \
        Rastan_HighScorePrepareSaveInPlace, \
        Rastan_HighScorePrepareSave_ARITY_SENTINEL)(__VA_ARGS__)

int Rastan_HighScoreReadEntry(
    const RastanHighScoreBlock *block,
    unsigned recordIndex,
    RastanHighScoreEntryView *outEntry);

int Rastan_HighScoreInsert(
    RastanHighScoreBlock *block,
    uint8_t sectionIndex,
    uint32_t score);

#ifdef __cplusplus
}
#endif

#endif
