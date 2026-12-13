/*
 CeimGS - Encounter definitions

 Reconstructed encounter selection and initialization routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_encounters.h"

/*
 * Resident:
 *   $9D3D -> type $02 green warrior
 *   $A3A9 -> type $1E sword warrior
 *   $A901 -> type $26 Chimera/Kemmler; unique parent of $28 fireball
 *   $B059 -> type $20 Many Armed Bug
 *
 * DCBB:
 *   $F04C/$F051/$F056 -> type $2A DCBB melee fighter, XTRA2 0/2/4
 *   $EC00 -> type $2C Medusa
 *
 * DCBSKEL:
 *   $EC00 -> type $40 Snake
 *   $F165 -> type $4C Goat Man
 *   $F6F9 -> type $62 Skeleton/Spartoy
 */

static const uint16_t kEncounterTargets[12][16] =
{
    {0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du},
    {0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0xB059u, 0xB059u, 0xB059u, 0xB059u},
    {0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0xA901u, 0xA901u, 0xA901u, 0xA901u, 0xB059u, 0xB059u, 0xB059u, 0xB059u},
    {0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0xA3A9u, 0xA3A9u, 0xA3A9u, 0xA3A9u, 0xA901u, 0xA901u, 0xA901u, 0xA901u, 0xB059u, 0xB059u, 0xB059u, 0xB059u},
    {0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF051u, 0xF051u, 0xF056u, 0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF04Cu},
    {0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF04Cu, 0xF051u, 0xF056u, 0xEC00u, 0xEC00u, 0xEC00u, 0xEC00u, 0xEC00u, 0xEC00u},
    {0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0xEC00u, 0xEC00u, 0xEC00u, 0xEC00u, 0xEC00u, 0xEC00u, 0xEC00u, 0xEC00u},
    {0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0xEC00u, 0xEC00u, 0xEC00u, 0xEC00u, 0xB059u, 0xB059u, 0xB059u, 0xB059u, 0xF165u, 0xF165u, 0xF165u, 0xF165u},
    {0x9D3Du, 0x9D3Du, 0xEC00u, 0xEC00u, 0xA901u, 0xA901u, 0xA901u, 0xB059u, 0xB059u, 0xB059u, 0xA3A9u, 0xA3A9u, 0xA3A9u, 0xF165u, 0xF165u, 0xF165u},
    {0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0xEC00u, 0xEC00u, 0xEC00u, 0xA901u, 0xA901u, 0xA901u, 0xB059u, 0xB059u, 0xB059u, 0xF165u, 0xF165u, 0xF165u},
    {0x9D3Du, 0x9D3Du, 0x9D3Du, 0x9D3Du, 0xA3A9u, 0xA3A9u, 0xA3A9u, 0xA901u, 0xA901u, 0xA901u, 0xB059u, 0xB059u, 0xB059u, 0xF6F9u, 0xF6F9u, 0xF6F9u},
    {0xB059u, 0xB059u, 0xB059u, 0xB059u, 0xA901u, 0xA901u, 0xA901u, 0xA901u, 0xB059u, 0xA901u, 0xEC00u, 0xEC00u, 0xF04Cu, 0xF04Cu, 0xF051u, 0xF056u}
};


uint16_t Rastan_EncounterClassFromFlag(uint16_t flgWord)
{
    return flgWord & 0x003Fu;
}

uint16_t Rastan_EncounterTarget(uint16_t encounterClass, uint16_t randomIndex)
{
    if (encounterClass < 1u || encounterClass > 12u)
        return 0u;
    return kEncounterTargets[encounterClass - 1u][randomIndex & 15u];
}

static RastanEncounterChoice MakeChoice(
    uint16_t target, RastanEncounterKind kind, uint16_t variant)
{
    RastanEncounterChoice c = { target, kind, variant };
    return c;
}

RastanEncounterChoice Rastan_EncounterChoiceForSlot(
    uint16_t encounterClass, uint16_t randomIndex)
{
    uint16_t target = Rastan_EncounterTarget(encounterClass, randomIndex);

    if (target == 0x9D3Du)
        return MakeChoice(target, RAST_ENCOUNTER_GREEN_WARRIOR, 0);
    if (target == 0xA3A9u)
        return MakeChoice(target, RAST_ENCOUNTER_SWORD_WARRIOR, 0);
    if (target == 0xA901u)
        return MakeChoice(target, RAST_ENCOUNTER_CHIMERA_KEMMLER, 0);
    if (target == 0xB059u)
        return MakeChoice(target, RAST_ENCOUNTER_MANY_ARMED_BUG, 0);

    if (encounterClass == 5u || encounterClass == 6u || encounterClass == 12u)
    {
        if (target == 0xEC00u)
            return MakeChoice(target, RAST_ENCOUNTER_MEDUSA, 0);
        if (target == 0xF04Cu)
            return MakeChoice(target, RAST_ENCOUNTER_DCBB_MELEE_CLIMBER, 0);
        if (target == 0xF051u)
            return MakeChoice(target, RAST_ENCOUNTER_DCBB_MELEE_CLIMBER, 2);
        if (target == 0xF056u)
            return MakeChoice(target, RAST_ENCOUNTER_DCBB_MELEE_CLIMBER, 4);
    }
    else
    {
        if (target == 0xEC00u)
            return MakeChoice(target, RAST_ENCOUNTER_SNAKE, 0);
        if (target == 0xF165u)
            return MakeChoice(target, RAST_ENCOUNTER_GOAT_MAN, 0);
        if (target == 0xF6F9u)
            return MakeChoice(target, RAST_ENCOUNTER_SKELETON, 0);
    }
    return MakeChoice(target, RAST_ENCOUNTER_UNKNOWN, 0);
}
