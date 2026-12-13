/*
 CeimGS - Item definitions

 Original item types, attributes and behavior definitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_items.h"

#define D(kind,shape,score) { (kind), (shape), (score) }

const RastanItemDropDef g_rastanItemDropTable[32] = {
    D(RAST_ITEM_JEWEL_BLUE,  0x0083,10),
    D(RAST_ITEM_JEWEL_BLUE,  0x0083,10),
    D(RAST_ITEM_JEWEL_BLUE,  0x0083,10),
    D(RAST_ITEM_JEWEL_BLUE,  0x0083,10),
    D(RAST_ITEM_JEWEL_BLUE,  0x0083,10),
    D(RAST_ITEM_JEWEL_BLUE,  0x0083,10),
    D(RAST_ITEM_JEWEL_BLUE,  0x0083,10),
    D(RAST_ITEM_JEWEL_BLUE,  0x0083,10),

    D(RAST_ITEM_JEWEL_GREEN, 0x0084,20),
    D(RAST_ITEM_JEWEL_GREEN, 0x0084,20),
    D(RAST_ITEM_JEWEL_GREEN, 0x0084,20),
    D(RAST_ITEM_JEWEL_GREEN, 0x0084,20),
    D(RAST_ITEM_JEWEL_GREEN, 0x0084,20),
    D(RAST_ITEM_JEWEL_GREEN, 0x0084,20),

    D(RAST_ITEM_JEWEL_RED,   0x0085,30),
    D(RAST_ITEM_JEWEL_RED,   0x0085,30),

    D(RAST_ITEM_GOLDEN_SHEEP,    0x0086,10),
    D(RAST_ITEM_SHIELD,          0x0087,10),
    D(RAST_ITEM_SHIELD,          0x0087,10),
    D(RAST_ITEM_MANTLE,          0x0088,15),
    D(RAST_ITEM_MANTLE,          0x0088,15),
    D(RAST_ITEM_ARMOR,           0x0089,20),
    D(RAST_ITEM_ARMOR,           0x0089,20),
    D(RAST_ITEM_MEDICINE_SMALL,  0x008A,10),
    D(RAST_ITEM_MEDICINE_SMALL,  0x008A,10),
    D(RAST_ITEM_MEDICINE_LARGE,  0x008B,20),
    D(RAST_ITEM_POISON_SMALL,    0x008C,100),
    D(RAST_ITEM_POISON_SMALL,    0x008C,100),
    D(RAST_ITEM_POISON_LARGE,    0x008D,200),
    D(RAST_ITEM_RING,            0x008E,30),
    D(RAST_ITEM_NECKLACE,        0x008F,10),
    D(RAST_ITEM_ROD,             0x0090,50)
};

#undef D

int Rastan_ShouldDropRandomItem(uint16_t randomValue)
{
    return (randomValue & 0x007Eu) < 0x0040u;
}

int Rastan_RandomItemTableIndex(uint16_t randomValue)
{
    uint16_t v = (uint16_t)(randomValue & 0x007Eu);
    return v < 0x0040u ? (int)(v >> 1) : -1;
}

uint16_t Rastan_DefenseUsesForScore(uint32_t score)
{
    if (score >= 10000u)
        return 9u;
    if (score >=  6000u)
        return 8u;
    if (score >=  3000u)
        return 7u;
    if (score >=  1000u)
        return 6u;
    return 5u;
}

uint16_t Rastan_DefenseDurationForScore(uint32_t score)
{
    /* Compatibility wrapper: the shipping value is a use count, not time. */
    return Rastan_DefenseUsesForScore(score);
}

uint16_t Rastan_TimedItemDurationForScore(uint32_t score)
{
    if (score >= 10000u)
        return 450u;
    if (score >=  6000u)
        return 375u;
    if (score >=  3000u)
        return 300u;
    if (score >=  1000u)
        return 225u;
    return 150u;
}

int Rastan_RodShouldChainKill(int16_t rodTimer,
                              uint16_t killedType,
                              uint16_t candidateType)
{
    return rodTimer >= 0 && killedType != 0u && killedType == candidateType;
}

/*
 * Type $5C update @ $03:3A13
 * --------------------------------
 * - finite DCB lifetime: $78 ticks at creation;
 * - Action1 is an even 0..$3E offset, equivalent to table index 0..31;
 * - shape table @ $03:3BC0;
 * - award/effect jump table @ $03:3C00;
 * - $3FC1 body-overlap bit $2000 dispatches the selected effect;
 * - Shield/Mantle can reject collection through their exact raw-state gate;
 * - accepted effects award/feedback then delete the DCB and DEC $6C.
 *
 * Score/effect order:
 * -------------------
 * Item-specific state is installed first, then the handler jumps to the
 * common item-award path at $3A76, which calls score routine $3498.
 *
 * Therefore Necklace pickup activates $45E9 before awarding its nominal 10
 * points.  Necklace consequently doubles its own pickup award to 20.
 *
 * Defensive items:
 * ----------------
 *
 * $3C96 returns 5/6/7/8/9 by current score and stores that value in $45E3.
 * This is NOT a timer.
 *
 * Shield  -> mode $45E5 = 0
 * Mantle  -> mode $45E5 = 1
 * Armor   -> mode $45E5 = 2
 *
 * The two resident player-damage entry points deliberately protect different
 * channels:
 *
 *   $3857, collision-record +$0E body/contact damage:
 *       Shield -> no reduction
 *       Mantle -> half damage, consume one use
 *       Armor  -> half damage, consume one use
 *
 *   $38C8, collision-record +$0C attack/projectile damage:
 *       Shield -> half damage, consume one use
 *       Mantle -> no reduction
 *       Armor  -> half damage, consume one use
 *
 * A protected hit performs one LSR (floor(damage/2)) and decrements $45E3.
 * The final use triggers HUD cleanup and leaves $45E3 at $FFFF inactive.
 *
 * Therefore Shield and Mantle are complementary specialist defenses, while
 * Armor protects both incoming-damage channels.
 *
 * Necklace / Rod:
 * ---------------
 *
 * $3C6B returns 150/225/300/375/450 by the same score bands.
 *
 * Necklace stores the value in $45E9.
 * Rod stores the value in $45EB.
 *
 * The frame path at $0319/$0321 decrements these timers once per frame.
 * The common score routine doubles all awards while $45E9 is nonnegative.
 *
 * Ring:
 * -----
 *
 * Ring clears persistent state $45E7 and shortens ordinary attack cleanup
 * from substep $0E to $08, as documented separately.
 *
 * Cloth:
 * ------
 *
 * Cloth remains absent from the exhaustive shipping $5C table and from the
 * resident pickup-shape run.  No normal Cloth DCB class is reconstructed.
 */
