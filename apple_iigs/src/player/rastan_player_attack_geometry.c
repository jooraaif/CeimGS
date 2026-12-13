/*
 CeimGS - Player attack geometry

 Reconstruct native weapon and attack collision geometry.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_attack_geometry.h"

#include <stddef.h>
#include <string.h>

static uint16_t AddSigned16(uint16_t base, int16_t delta)
{
    return (uint16_t)(base + (uint16_t)delta);
}

/* The original animation and hit rectangles are data-driven together.
 * Keep the authored directional components; the two facing tables are
 * not interchangeable with a generic sprite-width mirror. */
static const uint16_t kDamage[4] = {3u,6u,3u,6u};
static const uint16_t kNormalShapes[4][8] = {
    {0x44,0x46,0x48,0x49,0x49,0x49,0x47,0x45},
    {0x4B,0x4D,0x4F,0x50,0x50,0x50,0x4E,0x4C},
    {0x52,0x54,0x56,0x57,0x57,0x57,0x55,0x53},
    {0x59,0x5E,0x60,0x62,0x63,0x64,0x5F,0x5D}
};
static const int16_t kNormalBaseXNeg[8] = {-6,-9,5,11,11,11,-2,-8};
static const int16_t kNormalBaseXPos[8] = {5,9,-4,-11,-11,-11,2,8};
static const int16_t kNormalBaseY[8] = {-13,-7,-1,-7,-7,-7,0,-10};

/* $8450/$8490, $84D0/$8510, $8550/$8590; Fire Sword reuses Sword blocks. */
typedef struct Components { int16_t x0[8], x1[8], y0[8], y1[8]; } Components;
static const Components kNormalPos[3] = {
    {{-3,-3,-3,-12,-12,-12,-4,-5},{2,8,6,8,8,8,5,8},{-24,-2,-3,-5,-5,-5,-4,-18},{13,9,3,4,4,4,2,8}},
    {{-4,-8,-6,-16,-16,-16,-2,-7},{3,17,5,8,8,8,6,13},{-25,-2,-5,-5,-5,-5,-4,-24},{13,3,8,4,4,4,7,8}},
    {{-3,-8,-8,-31,-31,-31,-4,-7},{2,15,5,8,8,8,12,8},{-29,-18,-6,-5,-5,-5,-6,-14},{13,4,18,4,4,4,10,7}}
};
static const Components kNormalNeg[3] = {
    {{-2,-8,-6,-8,-8,-8,-5,-8},{3,3,3,12,12,12,4,5},{-24,-2,-3,-5,-5,-5,-4,-18},{13,9,3,4,4,4,2,8}},
    {{-3,-17,-5,-8,-8,-8,-6,-13},{4,8,6,16,16,16,2,7},{-25,-2,-5,-5,-5,-5,-4,-24},{13,3,8,4,4,4,7,8}},
    {{-2,-15,-5,-8,-8,-8,-12,-8},{3,8,8,31,31,31,4,7},{-29,-18,-6,-5,-5,-5,-6,-14},{13,4,18,4,4,4,10,7}}
};

static unsigned GeometryWeapon(unsigned weapon)
{
    return weapon == 3u ? 0u : weapon;
}

static int Phase8(uint16_t step2, unsigned *p)
{
    if ((step2 & 1u) != 0u || step2 > 14u)
        return 0;
    *p = (unsigned)(step2 >> 1);
    return 1;
}

/* Airborne primary actions select their own damage rule, independent
 * of the normal standing/crouching weapon damage table. */
static uint16_t EffectiveDamage(unsigned weapon, uint16_t action1)
{
    if (action1 >= 0x0008u && action1 < 0x0012u)
        return 6u;
    return kDamage[weapon];
}

/* $8343: four equipped-weapon rows, five words each. */
static const uint16_t kIdleShapes[4][5] = {
    {0x44,0x44,0x44,0x44,0x44},
    {0x4B,0x4B,0x4B,0x4B,0x4B},
    {0x52,0x52,0x52,0x52,0x52},
    {0x59,0x5A,0x5B,0x5B,0x5C}
};

int Rastan_PlayerPlanIdleWeaponGeometry(
    RastanPlayerWeapon weapon,
    uint16_t action1,
    uint16_t raw3061,
    uint8_t faceNegative,
    uint16_t playerX,
    uint16_t playerY,
    RastanPlayerAttackGeometryPlan *out)
{
    unsigned w = (unsigned)weapon;
    uint16_t bx;

    if (out == NULL || w >= 4u || raw3061 >= 5u)
        return 0;
    memset(out, 0, sizeof(*out));

    /* $8221 always publishes the disabled horizontal sentinel first. */
    out->left = 0x8000u;
    out->right = 0x8000u;
    out->writeMask = (uint8_t)(RAST_PLAYER_GEOM_WRITE_LEFT |
                             RAST_PLAYER_GEOM_WRITE_RIGHT);

    /* Shipping executes INC $3061, compares the old accumulator to 4, then STZ on old==4. */
    out->state.downSubphase3061 = (raw3061 == 4u) ? 0u : (uint16_t)(raw3061 + 1u);
    out->shape = kIdleShapes[w][raw3061];
    bx = AddSigned16(playerX, faceNegative ? -6 : 5);
    out->drawX = bx;

    if (action1 == 0x0006u)
    {
        out->drawY = AddSigned16(playerY, 1);
        return 1;
    }

    out->drawY = AddSigned16(playerY, -13);

    /* Action1 $0A JUMP_UP and $0E HIGH_JUMP_UP are offensive even with Action2==NONE. */
    if (action1 == 0x000Au || action1 == 0x000Eu)
    {
        out->damage = 3u;
        out->meleeEnabled = 1u;
        out->left = AddSigned16(bx, -3);
        out->right = AddSigned16(bx, 2);
        /* $82B1/$82B5: the second SBC inherits the first subtraction's borrow. */
        out->top = AddSigned16(playerY, playerY < 13u ? -38 : -37);
        out->bottom = playerY;
        out->sparkX = bx;
        out->sparkY = out->top;
        out->writeMask = RAST_PLAYER_GEOM_WRITE_ALL;
    }

    return 1;
}

int Rastan_PlayerPlanNormalAttackGeometry(
    RastanPlayerWeapon weapon,
    uint16_t action1,
    uint16_t step2,
    uint8_t faceNegative,
    uint16_t playerX,
    uint16_t playerY,
    RastanPlayerAttackGeometryPlan *out)
{
    unsigned p, w = (unsigned)weapon, gw;
    const Components *c;
    uint16_t bx, by;
    if (out == NULL || w >= 4u || !Phase8(step2, &p))
        return 0;
    memset(out, 0, sizeof(*out));
    out->state.step2 = step2;
    out->damage = EffectiveDamage(w, action1);
    out->meleeEnabled = 1u;
    out->writeMask = RAST_PLAYER_GEOM_WRITE_ALL;
    gw = GeometryWeapon(w);
    c = faceNegative ? &kNormalNeg[gw] : &kNormalPos[gw];
    bx = AddSigned16(playerX, faceNegative ? kNormalBaseXNeg[p] : kNormalBaseXPos[p]);
    by = AddSigned16(playerY, kNormalBaseY[p]);
    if (action1 == 0x0006u)
        by = AddSigned16(by, 14);
    out->left = AddSigned16(bx, c->x0[p]);
    out->right = AddSigned16(bx, c->x1[p]);
    out->top = AddSigned16(by, c->y0[p]);
    out->bottom = AddSigned16(by, c->y1[p]);
    /* The authored box is offset around the player origin. Select the
     * boundary farthest from Rastan so the burst clears the body. */
    {
        int16_t leftOffset = (int16_t)(out->left - playerX);
        int16_t rightOffset = (int16_t)(out->right - playerX);
        uint16_t leftDistance = (uint16_t)(leftOffset < 0 ? -leftOffset : leftOffset);
        uint16_t rightDistance = (uint16_t)(rightOffset < 0 ? -rightOffset : rightOffset);
        out->sparkX = leftDistance > rightDistance ? out->left : out->right;
    }
    out->sparkY = out->top;
    out->shape = kNormalShapes[w][p];
    out->drawX = bx;
    out->drawY = by;

    if (w == 3u)
    {
        out->sparkY = AddSigned16(out->sparkY, 5);
        if (step2 == 8u)
        {
            out->requestFireSwordProjectile = 1u;
            out->projectileMode = faceNegative ? 2u : 0u;
            out->projectileX = out->sparkX;
            out->projectileY = out->sparkY;
        }
    }
    return 1;
}

static const uint16_t kUpShapes[4][8] = {
    {0x44,0x44,0x44,0x44,0x44,0x44,0x44,0x44},
    {0x4B,0x4B,0x4B,0x4B,0x4B,0x4B,0x4B,0x4B},
    {0x52,0x52,0x52,0x52,0x52,0x52,0x52,0x52},
    {0x59,0x5A,0x5B,0x5B,0x5C,0x59,0x5A,0x5B}
};
static const int16_t kUpBaseXNeg[8] = {-6,-9,-6,-4,-4,-4,-6,-9};
static const int16_t kUpBaseXPos[8] = {5,8,5,3,3,3,5,8};
static const int16_t kUpBaseY[8] = {-13,-7,-23,-38,-38,-38,-23,-7};
static const int16_t kUpX0[4] = {-1,-3,-3,-1};
static const int16_t kUpX1[4] = {1,3,3,1};
static const int16_t kUpY0[4] = {-23,-24,-24,-23};

int Rastan_PlayerPlanUpAttackGeometry(
    RastanPlayerWeapon weapon,
    uint16_t action1,
    uint16_t step2,
    uint8_t faceNegative,
    uint16_t playerX,
    uint16_t playerY,
    RastanPlayerAttackGeometryPlan *out)
{
    unsigned p, w = (unsigned)weapon;
    uint16_t bx, by;
    if (out == NULL || w >= 4u || !Phase8(step2, &p))
        return 0;
    memset(out, 0, sizeof(*out));
    out->state.step2 = step2;
    out->damage = EffectiveDamage(w, action1);
    out->meleeEnabled = 1u;
    out->writeMask = RAST_PLAYER_GEOM_WRITE_ALL;
    bx = AddSigned16(playerX, faceNegative ? kUpBaseXNeg[p] : kUpBaseXPos[p]);
    by = AddSigned16(playerY, kUpBaseY[p]);
    out->left = AddSigned16(bx, kUpX0[w]);
    out->right = AddSigned16(bx, kUpX1[w]);
    out->top = AddSigned16(by, kUpY0[w]);
    out->bottom = by;
    out->sparkX = AddSigned16(out->left, 2);
    out->sparkY = out->top;
    out->shape = kUpShapes[w][p];
    out->drawX = bx;
    out->drawY = by;
    if (w == 3u && step2 == 8u)
    {
        out->requestFireSwordProjectile = 1u;
        out->projectileMode = 4u;
        out->projectileX = out->sparkX;
        out->projectileY = out->sparkY;
    }
    return 1;
}

static const uint16_t kDownPhase0Shapes[4] = {0x46,0x4D,0x54,0x5E};
static const uint16_t kDownShapes[4][8] = {
    {0x4A,0x4A,0x4A,0x4A,0x4A,0x4A,0x4A,0x4A},
    {0x51,0x51,0x51,0x51,0x51,0x51,0x51,0x51},
    {0x58,0x58,0x58,0x58,0x58,0x58,0x58,0x58},
    {0x65,0x66,0x67,0x67,0x68,0x65,0x66,0x67}
};

static void FillDownActiveRect(
    RastanPlayerAttackGeometryPlan *out,
    uint8_t faceNegative,
    uint16_t playerX,
    uint16_t playerY,
    int16_t yBaseOffset)
{
    uint16_t bx = AddSigned16(playerX, faceNegative ? -2 : 1);
    uint16_t by = AddSigned16(playerY, yBaseOffset);
    out->left = AddSigned16(bx, -8);
    out->right = AddSigned16(bx, 7);
    out->top = AddSigned16(by, -13);
    out->bottom = AddSigned16(by, 34);
    out->sparkX = AddSigned16(out->left, 6);
    out->sparkY = out->bottom;
    out->drawX = bx;
    out->drawY = by;
    out->meleeEnabled = 1u;
    out->writeMask = RAST_PLAYER_GEOM_WRITE_ALL;
}

int Rastan_PlayerPlanDownAttackGeometry(
    RastanPlayerWeapon weapon,
    uint16_t step2,
    uint16_t downSubphase3061,
    uint8_t faceNegative,
    uint16_t playerX,
    uint16_t playerY,
    RastanPlayerAttackGeometryPlan *out)
{
    unsigned w = (unsigned)weapon;
    if (out == NULL || w >= 4u || (step2 & 1u) != 0u || step2 > 6u)
        return 0;
    memset(out, 0, sizeof(*out));
    out->damage = 6u;
    out->state.step2 = step2;
    out->state.downSubphase3061 = downSubphase3061;
    out->left = 0x8000u;
    out->right = 0x8000u;
    out->writeMask = (uint8_t)(RAST_PLAYER_GEOM_WRITE_DAMAGE |
                             RAST_PLAYER_GEOM_WRITE_LEFT |
                             RAST_PLAYER_GEOM_WRITE_RIGHT);

    if (step2 == 0u)
    {
        out->shape = kDownPhase0Shapes[w];
        out->drawX = AddSigned16(playerX, faceNegative ? -4 : 3);
        out->drawY = AddSigned16(playerY, -8);
        out->state.step2 = 2u;
        return 1;
    }

    if (step2 == 2u)
    {
        FillDownActiveRect(out, faceNegative, playerX, playerY, -3);
        out->shape = kDownShapes[w][0];
        out->state.step2 = 4u;
        out->state.downSubphase3061 = 0u;
        return 1;
    }

    if (downSubphase3061 >= 5u)
        return 0;
    FillDownActiveRect(out, faceNegative, playerX, playerY, -1);
    out->shape = kDownShapes[w][downSubphase3061];
    out->state.downSubphase3061 = (uint16_t)(downSubphase3061 + 1u);

    if (out->state.downSubphase3061 >= 5u)
    {
        out->state.downSubphase3061 = 0u;
        if (step2 == 4u)
        {
            out->state.step2 = 6u;
            if (w == 3u)
            {
                out->sparkX = AddSigned16(out->sparkX, 1);
                out->requestFireSwordProjectile = 1u;
                out->projectileMode = 6u;
                out->projectileX = out->sparkX;
                out->projectileY = out->sparkY;
            }
        }
    }
    return 1;
}
