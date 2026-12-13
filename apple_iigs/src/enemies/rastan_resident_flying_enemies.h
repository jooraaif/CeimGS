/*
 CeimGS - Resident flying enemy behavior interface

 Types and declarations for resident flying enemy behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RESIDENT_FLYING_ENEMIES_H
#define RASTAN_RESIDENT_FLYING_ENEMIES_H

#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"

enum
{
    RAST_WINGED_MAN_TYPE = 0x4E,
    RAST_WINGED_MAN_LIFE = 6,
    RAST_WINGED_MAN_SCORE_UNITS = 5,

    RAST_BAT_TYPE = 0x50,
    RAST_BAT_LIFE = 3,
    RAST_BAT_SCORE_UNITS = 5,

    RAST_FLYING_PEST_TYPE = 0x5E,
    RAST_FLYING_PEST_IMPACT_TYPE = 0x24
};

typedef enum RastanResidentFlyingAction
{
    RAST_FLYING_FAST_PURSUIT = 0x00,
    RAST_FLYING_FINE_PURSUIT = 0x02
} RastanResidentFlyingAction;

/*
 * Winged Man and Bat use the same two-state controller architecture.
 * Their constructors differ primarily in type, life, and graphics family.
 */
extern const uint16_t g_rastanWingedManHandler;
extern const uint16_t g_rastanBatHandler;
extern const uint16_t g_rastanFlyingPestHandler;

/*
 * The resident $5E renderer chooses one of four 4-frame shape families
 * from its constructor variant field.  Keep the raw selector values because
 * the exact retail names of all four variants are not yet proven.
 */
extern const uint16_t g_rastanFlyingPestVariantSelectors[4];
extern const uint16_t g_rastanFlyingPestShapeCycles[16];

uint16_t Rastan_FlyingPestScoreUnits(uint16_t variantSelector);

#endif
