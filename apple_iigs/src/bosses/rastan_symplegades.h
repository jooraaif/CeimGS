/*
 CeimGS - Symplegades boss behavior interface

 Types and declarations for symplegades boss behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SYMPLEGADES_H
#define RASTAN_SYMPLEGADES_H

enum
{
    RAST_DCB_SYMPLEGADES = 0x6A,
    RAST_SYMPLEGADES_LIFE = 30,
    RAST_SYMPLEGADES_BOLT_COUNT = 5
};

typedef enum RastanSymplegadesState
{
    RAST_SYM_ROAM      = 0x00,
    RAST_SYM_CAST      = 0x02,
    RAST_SYM_INTRO     = 0x04,
    RAST_SYM_FALL_LAND = 0x06,
    RAST_SYM_TELEPORT  = 0x08
} RastanSymplegadesState;

extern const int16_t g_rastSymBoltVxLeft[5];
extern const int16_t g_rastSymBoltVxRight[5];
extern const int16_t g_rastSymBoltVy[5];

#endif
