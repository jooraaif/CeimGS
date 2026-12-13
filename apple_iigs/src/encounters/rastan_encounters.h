/*
 CeimGS - Encounter definitions interface

 Types and declarations for encounter definitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_ENCOUNTERS_H
#define RASTAN_ENCOUNTERS_H

#include <stdint.h>

#define RASTAN_ENCOUNTER_CLASS_COUNT 12u
#define RASTAN_ENCOUNTER_CHOICES 16u

typedef enum RastanEncounterKind
{
    RAST_ENCOUNTER_GREEN_WARRIOR = 0,
    RAST_ENCOUNTER_SWORD_WARRIOR,
    RAST_ENCOUNTER_MANY_ARMED_BUG,
    RAST_ENCOUNTER_CHIMERA_KEMMLER,
    RAST_ENCOUNTER_DCBB_MELEE_CLIMBER,
    RAST_ENCOUNTER_MEDUSA,
    RAST_ENCOUNTER_SNAKE,
    RAST_ENCOUNTER_GOAT_MAN,
    RAST_ENCOUNTER_SKELETON,
    RAST_ENCOUNTER_UNKNOWN
} RastanEncounterKind;

typedef struct RastanEncounterChoice
{
    uint16_t shippingTarget;
    RastanEncounterKind kind;
    uint16_t constructorVariant; /* exact XTRA2 for type $2A: 0/2/4 */
} RastanEncounterChoice;

uint16_t Rastan_EncounterClassFromFlag(uint16_t flgWord);
uint16_t Rastan_EncounterTarget(uint16_t encounterClass, uint16_t randomIndex);
RastanEncounterChoice Rastan_EncounterChoiceForSlot(
    uint16_t encounterClass, uint16_t randomIndex);

#endif
