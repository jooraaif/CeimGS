/*
 CeimGS - High-score table

 Reconstruct original score records, ranking and import operations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_highscore.h"

#include <string.h>

static const uint8_t kCommercialDefaults[RAST_HIGHSCORE_TOTAL_BYTES] = {
    0x65,0x00,0x60,0x00,0x03,0xDC,0x02,0x00,0x00,0x0A,0xCA,0xCF,0xCE,0xA0,0xC2,0xD2,
    0xCF,0xCF,0xCB,0xD3,0x03,0x2A,0x02,0x00,0x00,0x0A,0xCA,0xC9,0xCD,0xA0,0xD2,0xC1,
    0xD4,0xC3,0xCC,0xC6,0x02,0x6D,0x01,0x00,0x00,0x0A,0xC4,0xC1,0xD6,0xC9,0xC4,0xA0,
    0xD3,0xAE,0xA0,0xA0,0x01,0x53,0x00,0x00,0x00,0x0A,0xCA,0xCF,0xC8,0xCE,0xA0,0xC7,
    0xAE,0xA0,0xA0,0xA0,0x01,0x33,0x00,0x00,0x00,0x0A,0xCA,0xCF,0xC8,0xCE,0xA0,0xC2,
    0xAE,0xA0,0xA0,0xA0,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00
};

static uint16_t read16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read32(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static void write32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

void Rastan_HighScoreInitCommercialDefaults(RastanHighScoreBlock *block)
{
    if (block != 0)
        memcpy(block->bytes, kCommercialDefaults, sizeof(kCommercialDefaults));
}

void Rastan_HighScoreLoadShippingDefaults(RastanHighScoreBlock *block)
{
    Rastan_HighScoreInitCommercialDefaults(block);
}

uint8_t Rastan_HighScoreXor(const uint8_t *bytes, size_t byteCount)
{
    uint8_t value = 0u;
    size_t i;

    if (bytes == 0)
        return 0u;

    for (i = 0; i < byteCount; ++i)
        value ^= bytes[i];
    return value;
}

bool Rastan_HighScoreImport1216(
    RastanHighScoreBlock *block,
    const uint8_t *sourceBytes,
    size_t sourceAvailableBytes)
{
    uint16_t byteCount;

    if (block == 0 || sourceBytes == 0 || sourceAvailableBytes < 2u)
        return false;

    byteCount = read16(sourceBytes);
    if (byteCount == 0u || byteCount > RAST_HIGHSCORE_TOTAL_BYTES ||
        (size_t)byteCount > sourceAvailableBytes)
        return false;

    if (Rastan_HighScoreXor(sourceBytes, byteCount) != 0u)
        return false;

    memcpy(block->bytes, sourceBytes, byteCount);
    return true;
}

int Rastan_HighScoreImport(
    RastanHighScoreBlock *block,
    const uint8_t *source,
    size_t sourceBytes)
{
    if (block == 0)
        return 0;
    if (source == 0 || sourceBytes == 0u)
        return 1;
    return Rastan_HighScoreImport1216(block, source, sourceBytes) ? 1 : 0;
}

uint16_t Rastan_HighScoreFirstPlaceLo(const RastanHighScoreBlock *block)
{
    if (block == 0)
        return 0u;
    return read16(&block->bytes[RAST_HIGHSCORE_FIRST_SCORE_LO_OFFSET]);
}

uint16_t Rastan_HighScoreFirstPlaceHi(const RastanHighScoreBlock *block)
{
    if (block == 0)
        return 0u;
    return read16(&block->bytes[RAST_HIGHSCORE_FIRST_SCORE_HI_OFFSET]);
}

void Rastan_HighScorePrepareSaveInPlace(RastanHighScoreBlock *block)
{
    uint16_t byteCount;

    if (block == 0)
        return;

    byteCount = read16(block->bytes);
    if (byteCount == 0u || byteCount > RAST_HIGHSCORE_TOTAL_BYTES)
        return;

    block->bytes[byteCount - 1u] =
        Rastan_HighScoreXor(block->bytes, (size_t)byteCount - 1u);
}

size_t Rastan_HighScoreSerializeSave(
    const RastanHighScoreBlock *block,
    uint8_t *destination,
    size_t destinationBytes)
{
    uint16_t byteCount;

    if (block == 0 || destination == 0)
        return 0u;

    byteCount = read16(block->bytes);
    if (byteCount == 0u || byteCount > RAST_HIGHSCORE_TOTAL_BYTES ||
        (size_t)byteCount > destinationBytes)
        return 0u;

    memcpy(destination, block->bytes, byteCount);
    destination[byteCount - 1u] =
        Rastan_HighScoreXor(destination, (size_t)byteCount - 1u);
    return byteCount;
}

int Rastan_HighScoreReadEntry(
    const RastanHighScoreBlock *block,
    unsigned recordIndex,
    RastanHighScoreEntryView *outEntry)
{
    const uint8_t *r;

    if (block == 0 || outEntry == 0 || recordIndex >= RAST_HIGHSCORE_RECORD_COUNT)
        return 0;

    r = &block->bytes[RAST_HIGHSCORE_RECORDS_OFFSET +
                      recordIndex * RAST_HIGHSCORE_RECORD_BYTES];
    outEntry->sectionIndex = r[0];
    outEntry->score = read32(&r[1]);
    outEntry->nameLength = r[5];
    memcpy(outEntry->name, &r[6], RAST_HIGHSCORE_NAME_BYTES);
    return 1;
}

int Rastan_HighScoreInsert(
    RastanHighScoreBlock *block,
    uint8_t sectionIndex,
    uint32_t score)
{
    unsigned rank;
    uint8_t *base;
    uint8_t *record;
    uint32_t fifth;

    if (block == 0)
        return -1;

    base = &block->bytes[RAST_HIGHSCORE_RECORDS_OFFSET];
    fifth = read32(base + 4u * RAST_HIGHSCORE_RECORD_BYTES + 1u);
    if (score < fifth)
        return -1;

    for (rank = 0u; rank < RAST_HIGHSCORE_RANKED_COUNT; ++rank)
    {
        uint32_t existing = read32(base + rank * RAST_HIGHSCORE_RECORD_BYTES + 1u);
        if (score >= existing)
            break;
    }
    if (rank >= RAST_HIGHSCORE_RANKED_COUNT)
        rank = RAST_HIGHSCORE_RANKED_COUNT - 1u;

    memmove(base + (rank + 1u) * RAST_HIGHSCORE_RECORD_BYTES,
            base + rank * RAST_HIGHSCORE_RECORD_BYTES,
            (RAST_HIGHSCORE_RANKED_COUNT - rank) * RAST_HIGHSCORE_RECORD_BYTES);

    record = base + rank * RAST_HIGHSCORE_RECORD_BYTES;
    record[0] = sectionIndex;
    write32(&record[1], score);
    record[5] = 0x01u;
    record[6] = 0xA0u;
    record[7] = 0x00u;

    return (int)rank;
}
