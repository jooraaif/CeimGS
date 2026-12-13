/*
 CeimGS - Climbing warrior weapon rendering interface

 Types and declarations for climbing warrior weapon rendering.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_DCBB_WEAPON_COMPOSITOR_H
#define RASTAN_DCBB_WEAPON_COMPOSITOR_H

#include <stdbool.h>
#include <stdint.h>

#include "../dcb/rastan_dcb_runtime.h"
#include "../mechanics/rastan_collision_runtime.h"

enum
{
    RAST_DCBB_SECONDARY_RECORD_ADDR  = 0xFCB0,
    RAST_DCBB_WEAPON_DRAW_X_ADDR     = 0xFCBC,
    RAST_DCBB_WEAPON_DRAW_Y_ADDR     = 0xFCBE,
    RAST_DCBB_WEAPON_SHAPE_ADDR      = 0xFCC0
};

typedef struct RastanDcbbWeaponFrame
{
    bool validVariant;
    bool secondaryActive;
    uint16_t compositionFrame;

    RastanCollisionSecondaryRecord secondary;

    int16_t drawX;
    int16_t drawY;
    RastanShapeId shape;
} RastanDcbbWeaponFrame;

/*
 * Exact high-level reconstruction of shipping `$03:FB2B`.
 *
 * Valid XTRA2 variants are 0/2/4. For active attack STEP2 0..7 the function
 * builds the dynamic six-word secondary `$3FC1` record at `$FCB0` and the
 * weapon draw tuple `$FCBC/$FCBE/$FCC0`.
 *
 * Action2==0 or STEP2>=8 composes visual frame 0 but overwrites only
 * secondary.left with `$8000`, exactly as the shipping routine does.
 */
RastanDcbbWeaponFrame Rastan_DcbbComposeWeaponFrame(
    const RastanDcbView *fighter);

#endif
