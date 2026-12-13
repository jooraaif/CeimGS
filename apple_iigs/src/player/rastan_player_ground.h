/*
 CeimGS - Player ground movement interface

 Types and declarations for player ground movement.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_GROUND_H
#define RASTAN_PLAYER_GROUND_H

#include <stdbool.h>
#include <stdint.h>

#include "mechanics/rastan_terrain_primitives.h"

#define RASTAN_PLAYER_GROUND_SETUP_ADDR 0x029AB4u
#define RASTAN_PLAYER_GROUND_PROBE_ADDR 0x029C4Bu
#define RASTAN_PLAYER_ROW_TABLE_BASE    0xE1A000u
#define RASTAN_PLAYER_MAP_WORD_BASE     0x063000u

/* Exact constants installed by retail RASTAN1 $02:9AB4. */
#define RASTAN_PLAYER_GROUND_Y_BOTTOM   25
#define RASTAN_PLAYER_GROUND_X_LEFT     (-4)
#define RASTAN_PLAYER_GROUND_X_RIGHT    3

/* Raw map bits consumed by $02:9C4B. */
#define RASTAN_PLAYER_GROUND_HALF_MASK  0x2000u
#define RASTAN_PLAYER_GROUND_HARD_MASK  0x0040u
#define RASTAN_PLAYER_GROUND_HIGH_MASK  0x8000u

typedef struct RastanPlayerGroundProbeResult
{
    uint16_t resultWord;      /* A on RTS */
    bool carry;               /* C on RTS */

    uint32_t firstMapAddress;
    uint32_t secondMapAddress;
    uint16_t firstRawWord;
    uint16_t secondRawWord;
    bool secondSampleRead;
} RastanPlayerGroundProbeResult;

/*
 * Exact portable reconstruction of retail RASTAN1 $02:9C4B when called after
 * the standard player-box setup at $02:9AB4.
 *
 * rawA4 is the direct-page $A4 value maintained by the player/object contact
 * path.  A negative value is an immediate support override in the shipping
 * routine and returns A=$8000, C=1 without reading terrain memory.
 */
RastanPlayerGroundProbeResult Rastan_PlayerGroundProbe9C4B(
    uint16_t playerX,
    uint16_t playerY,
    int16_t rawA4,
    const RastanTerrainMemory *memory);

/* Convenience view for callers that only need the shipping Carry result. */
bool Rastan_PlayerGrounded9C4B(
    uint16_t playerX,
    uint16_t playerY,
    int16_t rawA4,
    const RastanTerrainMemory *memory);

#endif
