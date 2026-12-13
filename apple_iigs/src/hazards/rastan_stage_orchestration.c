/*
 CeimGS - Stage hazard orchestration

 Coordinate the native stage-specific environmental object services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_stage_orchestration.h"

#include "rastan_anti_piracy_payload.h"
#include "bosses/rastan_symplegades_runtime.h"

const uint16_t g_rastanSectionSpecialInitHandlers[12] = {
    0x421E, 0x421D, 0x424F,
    0x421D, 0x421D, 0x427D,
    0x421D, 0x421D, 0x42AB,
    0x42D9, 0x42E9, 0x4314
};

RastanSectionSpecialKind
Rastan_SectionSpecialKindForIndex(RastanSectionIndex section)
{
    switch (section)
    {
    case RAST_SECTION_R1A:
        return RAST_SECTION_SPECIAL_ANTI_PIRACY_PAYLOAD_PUBLICATION;
    case RAST_SECTION_R1B:
    case RAST_SECTION_R2A:
    case RAST_SECTION_R2B:
    case RAST_SECTION_R3A:
    case RAST_SECTION_R3B:
        return RAST_SECTION_SPECIAL_NONE;
    case RAST_SECTION_R1C:
        return RAST_SECTION_SPECIAL_BOSS_ARENA_GRATON;
    case RAST_SECTION_R2C:
        return RAST_SECTION_SPECIAL_BOSS_ARENA_SLAY;
    case RAST_SECTION_R3C:
        return RAST_SECTION_SPECIAL_BOSS_ARENA_SYMPLEGADES;
    case RAST_SECTION_R4A:
        return RAST_SECTION_SPECIAL_LIGHTNING;
    case RAST_SECTION_R4B:
        return RAST_SECTION_SPECIAL_FIRE_COLUMN_AND_OSCILLATING_ROCK;
    case RAST_SECTION_R4C:
        return RAST_SECTION_SPECIAL_FINAL_DRAGON;
    }
    return RAST_SECTION_SPECIAL_MISC_SETUP;
}

static void clear_result(
    RastanSectionSpecialKind kind,
    RastanSectionSpecialResult *out)
{
    if (out == NULL)
        return;
    out->kind = kind;
    out->primaryDcb = RASTAN_DCB_INVALID_INDEX;
    out->secondaryDcb = RASTAN_DCB_INVALID_INDEX;
    out->antiPiracyPublished = false;
}

static RastanDcbIndex alloc_configure_arena(
    RastanSectionIndex section,
    int16_t y,
    uint16_t xtra3,
    uint16_t xtra1,
    uint16_t xtra2)
{
    const int16_t inheritedX = (int16_t)((uint16_t)section << 1);
    RastanDcbIndex dcb = Rastan_DcbAlloc(0x0030u, inheritedX, y);
    RastanDcbView v;

    if (dcb == RASTAN_DCB_INVALID_INDEX)
        return dcb;

    v = Rastan_DcbRead(dcb);
    v.priority = 3u;
    v.xtra3 = xtra3;
    v.xtra1 = xtra1;
    v.xtra2 = xtra2;
    v.step1 = 0u;
    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

static RastanSectionSpecialStatus execute_r4b(
    const RastanSectionSpecialServices *services,
    RastanSectionSpecialResult *out)
{
    RastanDcbIndex fire;
    RastanDcbIndex rock;
    RastanDcbView v;
    uint16_t accepted;
    uint16_t second;

    if (services == NULL || services->rng16 == NULL)
        return RAST_SECTION_SPECIAL_MISSING_SERVICE;

    /* $42E9 -> $5FCB/$5FD5. */
    fire = Rastan_DcbAlloc(0x001Cu, 0x0110, 0x038F);
    if (fire == RASTAN_DCB_INVALID_INDEX)
        return RAST_SECTION_SPECIAL_ALLOCATION_FAILED;
    v = Rastan_DcbRead(fire);
    v.priority = 2u;
    v.timer = 0x7FFFu;
    v.action1 = 0x0004u;
    v.xtra1 = 0x1700u;
    Rastan_DcbWrite(fire, &v);

    /* $5EAC: reject RNG&$01FF values below $0080. */
    do {
        accepted = (uint16_t)(services->rng16(services->rngUser) & 0x01FFu);
    } while (accepted < 0x0080u);
    second = services->rng16(services->rngUser);

    rock = Rastan_DcbAlloc(0x0046u, 0x0120, 0x03A0);
    if (rock == RASTAN_DCB_INVALID_INDEX)
        return RAST_SECTION_SPECIAL_ALLOCATION_FAILED;

    v = Rastan_DcbRead(rock);
    v.priority = 3u;
    v.xtra3 = (uint16_t)((second & 0x001Fu) + 1u);
    v.step2 = v.xtra3;
    v.step1 = (uint16_t)(second & 0x0FFFu);
    v.xtra1 = accepted;
    v.timer = 0x7FFFu;
    v.xtra2 = 0x1707u;

    /* $42FE..$4313 section-specific rewrite after wrapper $5EA2. */
    v.action1 = 0x0006u;
    v.xtra4 = v.xtra1;
    v.xtra1 = 0u;
    v.step1 = 0x1B00u;
    Rastan_DcbWrite(rock, &v);

    if (out != NULL)
    {
        out->primaryDcb = fire;
        out->secondaryDcb = rock;
    }
    return RAST_SECTION_SPECIAL_OK;
}

RastanSectionSpecialStatus Rastan_SectionSpecialExecute(
    RastanSectionIndex section,
    int16_t incomingY,
    const RastanSectionSpecialServices *services,
    RastanSectionSpecialResult *out)
{
    RastanSectionSpecialKind kind;
    RastanDcbIndex first;
    RastanDcbIndex second;
    RastanDcbView v;

    if ((unsigned)section >= 12u)
        return RAST_SECTION_SPECIAL_BAD_SECTION;

    kind = Rastan_SectionSpecialKindForIndex(section);
    clear_result(kind, out);

    switch (section)
    {
    case RAST_SECTION_R1A:
        if (services == NULL ||
            !Rastan_AntiPiracyPublish(
                services->antiPiracyC068,
                services->antiPiracyPackedSource,
                services->antiPiracyPackedSourceSize,
                services->antiPiracyBank1Destination,
                services->antiPiracyBank1Capacity,
                services->antiPiracyBank0Destination,
                services->antiPiracyBank0Capacity))
            return (services == NULL) ?
                RAST_SECTION_SPECIAL_MISSING_SERVICE :
                RAST_SECTION_SPECIAL_PUBLICATION_FAILED;
        if (out != NULL)
            out->antiPiracyPublished = true;
        return RAST_SECTION_SPECIAL_OK;

    case RAST_SECTION_R1B:
    case RAST_SECTION_R2A:
    case RAST_SECTION_R2B:
    case RAST_SECTION_R3A:
    case RAST_SECTION_R3B:
        return RAST_SECTION_SPECIAL_OK;

    case RAST_SECTION_R1C:
        if (services == NULL || services->gratonKnives == NULL)
            return RAST_SECTION_SPECIAL_MISSING_SERVICE;
        first = alloc_configure_arena(section, 0x00F0, 0x0900, 0x003C, 0x00BC);
        if (first == RASTAN_DCB_INVALID_INDEX)
            return RAST_SECTION_SPECIAL_ALLOCATION_FAILED;
        second = Rastan_GratonConstruct(0x0078, 0x0140);
        if (second == RASTAN_DCB_INVALID_INDEX)
            return RAST_SECTION_SPECIAL_ALLOCATION_FAILED;
        Rastan_GratonInitKnives(services->gratonKnives);
        break;

    case RAST_SECTION_R2C:
        if (services == NULL || services->slayOrbs == NULL)
            return RAST_SECTION_SPECIAL_MISSING_SERVICE;
        first = alloc_configure_arena(section, 0x0168, 0x0A00, 0x0044, 0x00B4);
        if (first == RASTAN_DCB_INVALID_INDEX)
            return RAST_SECTION_SPECIAL_ALLOCATION_FAILED;
        second = Rastan_SlayConstruct(0x0078, 0x01A0);
        if (second == RASTAN_DCB_INVALID_INDEX)
            return RAST_SECTION_SPECIAL_ALLOCATION_FAILED;
        Rastan_SlayInitOrbs(services->slayOrbs);
        break;

    case RAST_SECTION_R3C:
        first = alloc_configure_arena(section, 0x0150, 0x0B00, 0x003C, 0x00BC);
        if (first == RASTAN_DCB_INVALID_INDEX)
            return RAST_SECTION_SPECIAL_ALLOCATION_FAILED;
        second = Rastan_SymplegadesConstruct(0x0078, 0x01A0);
        if (second == RASTAN_DCB_INVALID_INDEX)
            return RAST_SECTION_SPECIAL_ALLOCATION_FAILED;
        break;

    case RAST_SECTION_R4A:
        first = Rastan_DcbAlloc(
            0x006Cu,
            (int16_t)((uint16_t)section << 1),
            incomingY);
        if (first == RASTAN_DCB_INVALID_INDEX)
            return RAST_SECTION_SPECIAL_ALLOCATION_FAILED;
        v = Rastan_DcbRead(first);
        v.action1 = 0u;
        v.priority = 3u;
        Rastan_DcbWrite(first, &v);
        second = RASTAN_DCB_INVALID_INDEX;
        break;

    case RAST_SECTION_R4B:
        return execute_r4b(services, out);

    case RAST_SECTION_R4C:
        if (services == NULL || services->dragon == NULL)
            return RAST_SECTION_SPECIAL_MISSING_SERVICE;
        first = Rastan_DragonConstruct(services->dragon, 0x00A8, 0x01C0);
        if (first == RASTAN_DCB_INVALID_INDEX)
            return RAST_SECTION_SPECIAL_ALLOCATION_FAILED;
        second = RASTAN_DCB_INVALID_INDEX;
        break;

    default:
        return RAST_SECTION_SPECIAL_BAD_SECTION;
    }

    if (out != NULL)
    {
        out->primaryDcb = first;
        out->secondaryDcb = second;
    }
    return RAST_SECTION_SPECIAL_OK;
}
