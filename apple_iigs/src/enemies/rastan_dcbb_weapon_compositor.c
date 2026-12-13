/*
 CeimGS - Climbing warrior weapon rendering

 Compose the native weapon and actor drawing elements.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbb_weapon_compositor.h"

#include <string.h>

/*
 * Resident RASTAN1 tables used directly by overlay `$FB2B`.
 *
 * $8610: FACE-negative attachment X origin
 * $8620: FACE-nonnegative attachment X origin
 * $8630: attachment Y origin
 */
static const int16_t kAnchorXNegative[8] =
    {-6, -9, +5, +11, +11, +11, -2, -8};
static const int16_t kAnchorXNonnegative[8] =
    {+5, +9, -4, -11, -11, -11, +2, +8};
static const int16_t kAnchorY[8] =
    {-13, -7, -1, -7, -7, -7, 0, -10};

/*
 * Four 8-word geometry lanes at the XTRA2/FACE-selected resident base:
 *
 *   +$00 local left
 *   +$10 local right
 *   +$20 local top
 *   +$30 local bottom
 *
 * FACE nonnegative bases:
 *   sword $8450, axe $84D0, mace $8550
 *
 * FACE negative bases:
 *   sword $8490, axe $8510, mace $8590
 */
typedef struct RastanDcbbGeometryBank
{
    int16_t left[8];
    int16_t right[8];
    int16_t top[8];
    int16_t bottom[8];
} RastanDcbbGeometryBank;

static const RastanDcbbGeometryBank kGeometryNonnegative[3] = {
    {
        {-3,-3,-3,-12,-12,-12,-4,-5},
        {+2,+8,+6,+8,+8,+8,+5,+8},
        {-24,-2,-3,-5,-5,-5,-4,-18},
        {+13,+9,+3,+4,+4,+4,+2,+8}
    },
    {
        {-4,-8,-6,-16,-16,-16,-2,-7},
        {+3,+17,+5,+8,+8,+8,+6,+13},
        {-25,-2,-5,-5,-5,-5,-4,-24},
        {+13,+3,+8,+4,+4,+4,+7,+8}
    },
    {
        {-3,-8,-8,-31,-31,-31,-4,-7},
        {+2,+15,+5,+8,+8,+8,+12,+8},
        {-29,-18,-6,-5,-5,-5,-6,-14},
        {+13,+4,+18,+4,+4,+4,+10,+7}
    }
};

static const RastanDcbbGeometryBank kGeometryNegative[3] = {
    {
        {-2,-8,-6,-8,-8,-8,-5,-8},
        {+3,+3,+3,+12,+12,+12,+4,+5},
        {-24,-2,-3,-5,-5,-5,-4,-18},
        {+13,+9,+3,+4,+4,+4,+2,+8}
    },
    {
        {-3,-17,-5,-8,-8,-8,-6,-13},
        {+4,+8,+6,+16,+16,+16,+2,+7},
        {-25,-2,-5,-5,-5,-5,-4,-24},
        {+13,+3,+8,+4,+4,+4,+7,+8}
    },
    {
        {-2,-15,-5,-8,-8,-8,-12,-8},
        {+3,+8,+8,+31,+31,+31,+4,+7},
        {-29,-18,-6,-5,-5,-5,-6,-14},
        {+13,+4,+18,+4,+4,+4,+10,+7}
    }
};

/* DCBB `$FC02/$FC12/$FC22`, indexed by composed frame 0..7. */
static const RastanShapeId kWeaponShape[3][8] = {
    {0x0044,0x0046,0x0048,0x0049,0x0049,0x0049,0x0047,0x0045},
    {0x0719,0x071B,0x071D,0x071E,0x071E,0x071E,0x071C,0x071A},
    {0x071F,0x0721,0x0723,0x0724,0x0724,0x0724,0x0722,0x0720}
};

static int variant_index(uint16_t xtra2)
{
    switch (xtra2)
    {
    case 0: return 0;
    case 2: return 1;
    case 4: return 2;
    default: return -1;
    }
}

RastanDcbbWeaponFrame Rastan_DcbbComposeWeaponFrame(
    const RastanDcbView *fighter)
{
    RastanDcbbWeaponFrame out;
    const RastanDcbbGeometryBank *g;
    const int16_t *anchorX;
    uint16_t frame;
    bool faceNegative;
    int vi;

    memset(&out, 0, sizeof(out));
    if (fighter == 0)
        return out;

    vi = variant_index(fighter->xtra2);
    if (vi < 0)
        return out;

    out.validVariant = true;

    /*
     * `$FB2B` uses old STEP2 only when Action2 is nonzero and STEP2*2<$10.
     * Otherwise it forces X=0 before composing and later disables the
     * secondary record by writing `$8000` to `$FCB0`.
     */
    out.secondaryActive =
        fighter->action2 != 0u && fighter->step2 < 8u;
    frame = out.secondaryActive ? fighter->step2 : 0u;
    out.compositionFrame = frame;

    faceNegative = ((int16_t)fighter->face < 0);
    anchorX = faceNegative ? kAnchorXNegative : kAnchorXNonnegative;
    g = faceNegative ? &kGeometryNegative[vi] : &kGeometryNonnegative[vi];

    out.drawX = (int16_t)(fighter->x + anchorX[frame]);
    out.drawY = (int16_t)(fighter->y + kAnchorY[frame]);

    out.secondary.left = (int16_t)(anchorX[frame] + g->left[frame]);
    out.secondary.right = (int16_t)(anchorX[frame] + g->right[frame]);
    out.secondary.top = (int16_t)(kAnchorY[frame] + g->top[frame]);
    out.secondary.bottom = (int16_t)(kAnchorY[frame] + g->bottom[frame]);

    /*
     * `$FBCD` points at `$FCB0` for FACE nonnegative and `$FCB2` for FACE
     * negative; that selected horizontal boundary is copied to `$FCB8`.
     * No instruction in DCBB or resident RASTAN1 writes `$FCBA`, whose
     * shipping initial word is zero.
     */
    out.secondary.impactX =
        faceNegative ? out.secondary.right : out.secondary.left;
    out.secondary.impactY = 0;

    out.shape = (RastanShapeId)(kWeaponShape[vi][frame] | fighter->face);

    if (!out.secondaryActive)
        out.secondary.left = INT16_MIN;  //out.secondary.left=(int16_t)0x8000;

    return out;
}
