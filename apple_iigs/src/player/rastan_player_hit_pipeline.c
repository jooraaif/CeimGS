/*
 CeimGS - Player hit pipeline

 Reconstruct native hit processing and damage-related state transitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_hit_pipeline.h"

RastanAcceptedHit Rastan_DecodeAcceptedHit(uint16_t rawResult)
{
    RastanAcceptedHit r;
    r.accepted = (rawResult & RAST_HIT_RESULT_ACCEPTED_FLAG) != 0;
    r.damage = (uint16_t)(rawResult & 0x00FFu);
    return r;
}

int Rastan_TargetCanAcceptHit(int16_t hitCooldown)
{
    return hitCooldown < 0;
}

int16_t Rastan_TargetAcceptedHitCooldown(void)
{
    return RAST_TARGET_HIT_COOLDOWN_INIT;
}

int16_t Rastan_TargetAdvanceHitCooldown(int16_t hitCooldown)
{
    /*
     * Shipping object dispatcher decrements $2F71,X once per target update.
     * The ordinary inactive state is $FFFF.  Keep 16-bit wrap semantics.
     */
    return (int16_t)((uint16_t)hitCooldown - 1u);
}

uint16_t Rastan_ApplyPlayerDamage(uint16_t life, uint16_t damage)
{
    return damage >= life ? 0u : (uint16_t)(life - damage);
}

uint16_t Rastan_BossIncomingDamage(unsigned bossOverlay, uint16_t damage)
{
    /*
     * DCB1/DCB2/DCB3:
     *   JSR $3FC1
     *   AND #$00FF
     *   STA $0C
     *   life -= $0C
     *
     * DCB4:
     *   JSR $3FC1
     *   AND #$00FF
     *   ASL
     *   STA $0C
     *   bossLife -= $0C
     */
    return bossOverlay == 4u ? (uint16_t)(damage << 1) : damage;
}

/*
 * SHIPPING PLAYER->TARGET HIT PIPELINE
 * ====================================
 *
 * Common overlap routine: $03:3FC1
 *
 * The routine first performs rectangle overlap between the target-supplied
 * vulnerability record and the player attack rectangle in $8B52..$8B58.
 *
 * When overlap succeeds, the player-attack branch checks target word:
 *
 *   $2F71,X
 *
 * with its sign bit:
 *
 *   negative     -> target may accept a new hit
 *   nonnegative  -> current overlap is suppressed
 *
 * On the first accepted hit:
 *
 *   $2F71,X = 3
 *
 * The global target-update loop at $03:33F0 executes DEC $2F71,X once per
 * object update.  Therefore:
 *
 *   accepted hit
 *     3 -> 2 -> 1 -> 0 -> $FFFF
 *
 * and the next hit is accepted only after four target update passes.
 *
 * This is per-target suppression, not a global player-attack lockout.
 *
 * HIT SPARK
 * ---------
 *
 * On accepted hit, $3FC1 loads:
 *
 *   X = $8B5A
 *   Y = $8B5C
 *   A = 8
 *
 * and calls $3807, creating resident type-$08 generic hit spark.
 *
 * $8B5A/$8B5C are authored by the active player attack builder.  They are
 * not calculated from the rectangle intersection itself.
 *
 * Examples:
 *
 *   normal attack:
 *       $8B5A = attack rectangle X-origin
 *       $8B5C = attack rectangle Y-origin
 *
 *   upward/downward variants:
 *       use their own small X adjustment before storing the hotspot.
 *
 * RETURN CONTRACT
 * ---------------
 *
 * Accepted player hit:
 *
 *   A/result = $8000 | $8B50
 *
 * where $8B50 is the already-reconstructed player attack damage word.
 *
 * No accepted hit:
 *
 *   low damage byte is zero.
 *
 * The common overlap routine deliberately does NOT subtract enemy/boss life.
 * The target controller consumes the returned low-byte damage.
 *
 * ORDINARY HP TARGETS
 * -------------------
 *
 * Proven resident/overlay HP-based callers (including Winged Man, Bat,
 * DCBB/DCBSKEL combatants and DCB1..DCB3 boss hit paths) use:
 *
 *   JSR $3FC1
 *   AND #$00FF
 *   BEQ/BNE no-hit split
 *   STA $0C
 *   targetLife -= $0C
 *
 * Their target-specific code then decides whether to continue, enter hit
 * reaction, award score, drop an item or die.
 *
 * Some object classes intentionally use a different contract:
 *
 *   - one-hit objects can destroy immediately on any nonzero returned damage;
 *   - stage mechanisms can use overlap with no HP subtraction;
 *   - special states may omit/present vulnerability rectangles selectively.
 *
 * Therefore $3FC1 must remain a collision/hit-acceptance primitive, not be
 * reconstructed as "DamageEnemy()".
 *
 * BOSS DAMAGE
 * -----------
 *
 * DCB1:
 *   accepted low-byte damage is subtracted directly.
 *
 * DCB2:
 *   accepted low-byte damage is subtracted directly.
 *
 * DCB3:
 *   accepted low-byte damage is subtracted directly.
 *
 * DCB4:
 *   after AND #$00FF, the hit path executes ASL before storing/subtracting.
 *   The DCB4 boss therefore takes 2x the ordinary accepted player damage.
 *
 * This multiplier is target-side.  It does not alter $8B50 or the common
 * $3FC1 result seen by other targets.
 */
