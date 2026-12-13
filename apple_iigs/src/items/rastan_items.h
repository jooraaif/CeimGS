/*
 CeimGS - Item definitions interface

 Types and declarations for item definitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_ITEMS_H
#define RASTAN_ITEMS_H

#include <stdint.h>

typedef enum RastanItemKind
{
    RAST_ITEM_JEWEL_BLUE,
    RAST_ITEM_JEWEL_GREEN,
    RAST_ITEM_JEWEL_RED,
    RAST_ITEM_GOLDEN_SHEEP,
    RAST_ITEM_SHIELD,
    RAST_ITEM_MANTLE,
    RAST_ITEM_ARMOR,
    RAST_ITEM_MEDICINE_SMALL,
    RAST_ITEM_MEDICINE_LARGE,
    RAST_ITEM_POISON_SMALL,
    RAST_ITEM_POISON_LARGE,
    RAST_ITEM_RING,
    RAST_ITEM_NECKLACE,
    RAST_ITEM_ROD
} RastanItemKind;

typedef struct RastanItemDropDef
{
    RastanItemKind item;
    uint16_t shape;
    uint16_t score;
} RastanItemDropDef;

extern const RastanItemDropDef g_rastanItemDropTable[32];

int Rastan_ShouldDropRandomItem(uint16_t randomValue);
int Rastan_RandomItemTableIndex(uint16_t randomValue);

/*
 * Exact shipping score-band helpers:
 *
 * $03:3C96 -> 5/6/7/8/9 defensive uses
 * $03:3C6B -> 150/225/300/375/450 Necklace/Rod timer
 */
uint16_t Rastan_DefenseUsesForScore(uint32_t score);
uint16_t Rastan_TimedItemDurationForScore(uint32_t score);

/* Compatibility alias retained for older reconstructed callers. */
uint16_t Rastan_DefenseDurationForScore(uint32_t score);

int Rastan_RodShouldChainKill(int16_t rodTimer,
                              uint16_t killedType,
                              uint16_t candidateType);

#define RASTAN_ROD_GAMEPLAY_EFFECT_PROVEN 1u

#endif
