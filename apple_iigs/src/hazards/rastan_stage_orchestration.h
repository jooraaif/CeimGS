/*
 CeimGS - Stage hazard orchestration interface

 Types and declarations for stage hazard orchestration.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_STAGE_ORCHESTRATION_H
#define RASTAN_STAGE_ORCHESTRATION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dcb/rastan_dcb_runtime.h"
#include "bosses/rastan_graton_runtime.h"
#include "bosses/rastan_slay_runtime.h"
#include "bosses/rastan_dragon_runtime.h"

typedef enum RastanSectionIndex
{
    RAST_SECTION_R1A = 0,
    RAST_SECTION_R1B = 1,
    RAST_SECTION_R1C = 2,
    RAST_SECTION_R2A = 3,
    RAST_SECTION_R2B = 4,
    RAST_SECTION_R2C = 5,
    RAST_SECTION_R3A = 6,
    RAST_SECTION_R3B = 7,
    RAST_SECTION_R3C = 8,
    RAST_SECTION_R4A = 9,
    RAST_SECTION_R4B = 10,
    RAST_SECTION_R4C = 11
} RastanSectionIndex;

/* Shipping resident table at $02:4205, dispatched by $02:41FD. */
extern const uint16_t g_rastanSectionSpecialInitHandlers[12];

typedef enum RastanSectionSpecialKind
{
    RAST_SECTION_SPECIAL_ANTI_PIRACY_PAYLOAD_PUBLICATION,
    RAST_SECTION_SPECIAL_MISC_SETUP =
        RAST_SECTION_SPECIAL_ANTI_PIRACY_PAYLOAD_PUBLICATION,
    RAST_SECTION_SPECIAL_NONE,
    RAST_SECTION_SPECIAL_BOSS_ARENA_GRATON,
    RAST_SECTION_SPECIAL_BOSS_ARENA_SLAY,
    RAST_SECTION_SPECIAL_BOSS_ARENA_SYMPLEGADES,
    RAST_SECTION_SPECIAL_LIGHTNING,
    RAST_SECTION_SPECIAL_FIRE_COLUMN_AND_OSCILLATING_ROCK,
    RAST_SECTION_SPECIAL_FINAL_DRAGON
} RastanSectionSpecialKind;

RastanSectionSpecialKind
Rastan_SectionSpecialKindForIndex(RastanSectionIndex section);

typedef uint16_t (*RastanSectionSpecialRngFn)(void *user);

typedef struct RastanSectionSpecialServices
{
    /* R1A $421E / Pass141 publication memory. */
    uint16_t *antiPiracyC068;
    const uint8_t *antiPiracyPackedSource;
    size_t antiPiracyPackedSourceSize;
    uint8_t *antiPiracyBank1Destination;
    size_t antiPiracyBank1Capacity;
    uint8_t *antiPiracyBank0Destination;
    size_t antiPiracyBank0Capacity;

    /* Overlay-private state explicitly seeded by the retail constructors. */
    RastanGratonKnifeSystem *gratonKnives;
    RastanSlayOrbSystem *slayOrbs;
    RastanDragonPrivate *dragon;

    /* R4B $5EAC exact resident RNG service. */
    RastanSectionSpecialRngFn rng16;
    void *rngUser;
} RastanSectionSpecialServices;

typedef enum RastanSectionSpecialStatus
{
    RAST_SECTION_SPECIAL_OK = 0,
    RAST_SECTION_SPECIAL_BAD_SECTION,
    RAST_SECTION_SPECIAL_MISSING_SERVICE,
    RAST_SECTION_SPECIAL_ALLOCATION_FAILED,
    RAST_SECTION_SPECIAL_PUBLICATION_FAILED
} RastanSectionSpecialStatus;

typedef struct RastanSectionSpecialResult
{
    RastanSectionSpecialKind kind;
    RastanDcbIndex primaryDcb;
    RastanDcbIndex secondaryDcb;
    bool antiPiracyPublished;
} RastanSectionSpecialResult;

/*
 * Portable execution of the complete retail $02:41FD/$4205 section-special
 * dispatch. `incomingY` preserves the caller's live Y register for R4A,
 * whose $42D9 allocator does not load Y before JSR $3807.
 */
RastanSectionSpecialStatus Rastan_SectionSpecialExecute(
    RastanSectionIndex section,
    int16_t incomingY,
    const RastanSectionSpecialServices *services,
    RastanSectionSpecialResult *out);

#endif
