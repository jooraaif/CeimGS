/*
 CeimGS - Dragon boss behavior

 Native Dragon state, movement and attack routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dragon.h"

/*
 * DCB4 is a three-object encounter:
 *
 *   $7A master dragon
 *   $7C fire-breath stream
 *   $7E death/explosion controller
 *
 * The $7C renderer selects 6 trajectory families x 9 growth frames.
 * The master owns a private 100-point health pool and a six-state controller.
 *
 * Outgoing damage-channel audit:
 *
 * All three DCB4 $3FC1 call sites use work record $F21A:
 *
 *   +$0C = 0
 *   +$0E = 8
 *
 * Two calls belong to the master-dragon collision path; one belongs to the
 * type-$7C fire-breath stream handler. Dynamic code changes rectangle
 * origin/bounds but leaves the damage words unchanged.
 *
 * Therefore both proven Dragon outgoing damage sources are Mantle/Armor-
 * protected and are not reduced by Shield.
 */

/*
 * Collision timing:
 * - all 6 master Action1 states enter common collision routine $EF8F;
 * - master update performs a broad collision pass and, if no incoming player hit was
 *   accepted by that pass, a second pose-dependent collision pass;
 * - type $7C fire breath calls $3FC1 on every one of 9 growth frames ($00..$10)
 *   and frees itself only after advancing to $12.
 */

/*
 * AI selection:
 *   breath helper runs before Action1 dispatch;
 *   after cooldown expiry, breath requires Action1 != $0A and |dx|<80;
 *   successful trigger reloads cooldown to (RNG & $0F)+20 = 20..35.
 *
 *   Aim is geometry-selected by $EF29, not random:
 *     5 geometric selectors $00/$04/$08/$0C/$10
 *     -> 6 rendered trajectory families 0/2/4/6/8/10 because selector $10
 *        splits according to previous Action1 ($08 keeps family 8; otherwise 10).
 */
