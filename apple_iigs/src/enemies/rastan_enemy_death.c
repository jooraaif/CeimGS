/*
 CeimGS - Enemy death handling

 Native destruction, score and effect transitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_enemy_death.h"

int Rastan_RandomDropIndex(uint16_t randomValue)
{
    uint16_t v = (uint16_t)(randomValue & RAST_RANDOM_DROP_MASK);
    if (v >= RAST_RANDOM_DROP_THRESHOLD)
        return -1;
    return (int)(v >> 1);
}

RastanDeathPolicy Rastan_EnemyDeathPolicy(uint16_t dcbType)
{
    switch (dcbType)
    {
    /* Resident/common + shared-overlay classes that terminate through $397C. */
    case 0x02: /* green warrior */
    case 0x1E: /* sword warrior */
    case 0x20: /* Many Armed Bug */
    case 0x26: /* Chimera/Kemmler */
    case 0x2A: /* DCBB rope-climbing melee fighter */
    case 0x2C: /* Medusa */
    case 0x40: /* Snake */
    case 0x4C: /* Goat Man */
    case 0x62: /* Skeleton / Spartoy */
        return RAST_DEATH_RANDOM_DROP_THEN_EXPLOSION;

    /* These proven deaths use $39E9 and do not enter the $397C roll. */
    case 0x48: /* Fish */
    case 0x4E: /* Winged Man */
    case 0x50: /* Bat */
        return RAST_DEATH_EXPLOSION_NO_RANDOM_DROP;

    case 0x5E: /* small flying pest -> type $24 */
        return RAST_DEATH_IMPACT_CONVERSION;

    default:
        return RAST_DEATH_CLASS_SPECIFIC;
    }
}

/*
 * SHIPPING DEATH/ITEM ARCHITECTURE
 * ================================
 *
 * $03:397C -- random-drop death
 * --------------------------------
 *
 *   JSR $D107          ; resident RNG
 *   AND #$007E
 *   CMP #$0040
 *   BCS no_drop
 *
 *   PHA
 *   ... enemy X/Y ...
 *   LDA #$005C
 *   JSR $3807          ; allocate type $5C
 *   LDA #1
 *   STA shapeSet,X
 *   PLA
 *   STA action1,X      ; exact even 0..62 item selector
 *
 * no_drop:
 *   ...
 *   type = $06
 *   step1 = 0
 *   draw first destruction frame
 *
 * Assuming the RNG low seven bits are uniform:
 *
 *   no drop           = 32 / 64 = 50%
 *   each table slot   =  1 / 64 = 1.5625% per eligible kill
 *   conditional slot probability = 1 / 32
 *
 * The duplicate entries in g_rastanItemDropTable[] are therefore the complete
 * item weighting mechanism.
 *
 *
 * $03:39E9 -- no-drop destruction
 * --------------------------------
 *
 * This path converts the current object directly to the common type-$06
 * destruction explosion without executing the $397C random-item roll.
 *
 * Proven users include Fish, Winged Man, Bat and DCB1..DCB3 boss death paths.
 * The round bosses additionally continue into progression logic.
 *
 *
 * ROD INTERACTION
 * ---------------
 *
 * $397C also tests the active Rod state ($45EB).  While Rod is active it
 * copies the dying object's DCB type into the one-frame $45ED->$45EF type
 * broadcast before converting the object to type $06.
 *
 * Therefore the Rod same-type purge hook is structurally tied to the
 * $397C random-drop death family.  Classes whose terminal path is $39E9 or
 * type-$24 impact conversion do not execute this broadcast at their local
 * death site.
 */
