/*
 CeimGS - Terrain definitions

 Native terrain flags, coordinates and shared terrain data definitions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_TERRAIN_H
#define RASTAN_TERRAIN_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Shipping final .FLG word.
 *
 * The low byte is packed rather than being eight independent terrain flags:
 *   bits 0..5  encounter-zone class (shipping assets use 0..12)
 *   bit 6      special-ground/support override
 *   bit 7      encounter-variant marker; exact meaning still open
 *
 * No shipping RASTAN1/DCB gameplay consumer was found that branches on
 * $0080 by itself. Encounter lookup masks with $003F and therefore ignores it.
 */
enum
{
    RAST_FLG_ENCOUNTER_CLASS_MASK = 0x003Fu,
    RAST_FLG_SPECIAL_GROUND  = 0x0040u,
    RAST_FLG_ENCOUNTER_VARIANT = 0x0080u,

    RAST_FLG_WATER_FATAL = 0x0100u,
    RAST_FLG_FIRE_FATAL  = 0x0200u,
    RAST_FLG_MUD         = 0x0400u,
    RAST_FLG_SLIDE       = 0x0800u,
    RAST_FLG_ROPE        = 0x1000u,

    RAST_FLG_FATAL_MASK  = 0x0300u,
    /* $2000: only x-within-cell >= 8 is promoted to ground/solid. */
    RAST_FLG_RIGHT_HALF_SOLID = 0x2000u,

    /* Final .FLG collision classes used by $36F9/$3750/$9C4B. */
    RAST_FLG_WALL_SOLID = 0x4000u,
    RAST_FLG_FULL_SOLID = 0x8000u
};


static inline uint16_t Rastan_EncounterClass(uint16_t f)
{
    return f & RAST_FLG_ENCOUNTER_CLASS_MASK;
}

static inline bool Rastan_FlagHasEncounterVariant(uint16_t f)
{
    return (f & RAST_FLG_ENCOUNTER_VARIANT) != 0;
}

static inline bool Rastan_FlagHasSpecialGround(uint16_t f)
{
    return (f & RAST_FLG_SPECIAL_GROUND) != 0;
}

static inline bool Rastan_FlagHasWaterFatal(uint16_t f)
{
    return (f & RAST_FLG_WATER_FATAL) != 0;
}

static inline bool Rastan_FlagHasFireFatal(uint16_t f)
{
    return (f & RAST_FLG_FIRE_FATAL) != 0;
}

static inline bool Rastan_FlagHasMud(uint16_t f)
{
    return (f & RAST_FLG_MUD) != 0;
}

static inline bool Rastan_FlagHasSlide(uint16_t f)
{
    return (f & RAST_FLG_SLIDE) != 0;
}

static inline bool Rastan_FlagHasRope(uint16_t f)
{
    return (f & RAST_FLG_ROPE) != 0;
}

static inline bool Rastan_FlagIsRightHalfSolid(uint16_t f)
{
    return (f & RAST_FLG_RIGHT_HALF_SOLID) != 0;
}

static inline bool Rastan_FlagHasWallSolid(uint16_t f)
{
    return (f & RAST_FLG_WALL_SOLID) != 0;
}

static inline bool Rastan_FlagHasFullSolid(uint16_t f)
{
    return (f & RAST_FLG_FULL_SOLID) != 0;
}

#endif
