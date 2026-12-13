/*
 CeimGS - Lightning hazard behavior

 Original lightning action definitions and effect routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_lightning.h"

/*
 * Type $6C @ $03:7DDD
 *
 * Created automatically by the RND4A phase initializer at $03:42D9.
 *
 * Exact Action1 flow recovered from shipping RASTAN1:
 *
 *   $00  choose wait = (random & $003F) + $0014  -> exact 20..83 ticks
 *   $02  count down; on expiry choose strike origin and enter $04
 *   $04  trigger strike sound/event, then fall through into $06
 *   $06  apply SHR palette flash and render the segmented bolt
 *   $08  restore the normal palette and return to $00
 *
 * Strike placement at the $02->$04 transition:
 *
 *   Y = random | $FFC0
 *       -> signed -64..-1 in the controller's coordinate space
 *
 *   X = cameraX + ((random >> 8) & $007F)
 *       -> a randomized 128-unit horizontal window relative to the camera
 *
 * The flash phase writes directly to Super Hi-Res palette memory in bank $E1:
 *
 *   strike palette:
 *     $E1:9E2A = $0B00
 *     $E1:9E34 = $0FD0
 *     $E1:9E36 = $0F40
 *
 *   restore palette:
 *     $E1:9E2A = $0900
 *     $E1:9E34 = $0F70
 *     $E1:9E36 = $0C00
 *
 * Renderer helpers $7ECC/$7EE3 assemble the bolt from group-$15 shapes:
 *
 *   $1516, $1517, $1518, $1519
 *
 * Important correction:
 * The complete $7DDD controller contains no JSR $3FC1 rectangle-overlap call
 * and no JSR $38C8 player-damage call.  Therefore damage semantics are NOT
 * attributed to type $6C unless a separate external consumer is proven.
 */
