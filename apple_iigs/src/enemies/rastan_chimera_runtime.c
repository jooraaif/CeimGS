/*
 CeimGS - Chimera runtime

 Bind native behavior to resident object state and animation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_chimera_runtime.h"
#include "rastan_resident_range.h"

static const RastanShapeId kGroundShapes[12] = {
    0x0600,0x0600,0x0600,
    0x0601,0x0601,0x0601,
    0x0602,0x0602,0x0602,
    0x0601,0x0601,0x0601
};

static const int16_t kRiseY[5] = {-3,-3,-2,-1,-1};
static const int16_t kFallY[6] = { 1, 1, 1, 2, 2, 3};
static const int16_t kLedgeStartY[4] = {1,2,3,4};
static const int16_t kStepUpY[5] = {-6,-6,-6,-6,-8};
static const int16_t kSettleY[4] = {-4,-2,-1,-1};

static const RastanShapeId kAttackShapes[18] = {
    0x0607,0x0607,0x0607,
    0x0608,0x0608,0x0608,
    0x0609,0x0609,0x0609,0x0609,0x0609,0x0609,
    0x0608,0x0608,0x0608,
    0x0607,0x0607,0x0607
};

static const int16_t kFireballY[20] = {
    0,0,1,1,1,2,2,2,3,3,3,4,4,4,5,5,5,6,6,6
};
static const int16_t kFireballX[4][20] = {
    {-6,-6,-6,-5,-5,-5,-4,-4,-4,-3,-3,-3,-2,-2,-2,-1,-1,-1,0,0},
    { 6, 6, 6, 5, 5, 5, 4, 4, 4, 3, 3, 3, 2, 2, 2, 1, 1, 1,0,0},
    {-5,-5,-4,-4,-4,-4,-3,-3,-3,-2,-2,-2,-2,-2,-1,-1,-1,-1,0,0},
    { 5, 5, 4, 4, 4, 4, 3, 3, 3, 2, 2, 2, 2, 2, 1, 1, 1, 1,0,0}
};
static const RastanShapeId kFireballArcShapes[20] = {
    0x060D,0x060D,0x060D,0x060D,0x060D,
    0x060E,0x060E,0x060E,0x060E,0x060E,
    0x060F,0x060F,0x060F,0x060F,0x060F,
    0x0610,0x0610,0x0610,0x0610,0x0610
};

void Rastan_ChimeraSyncFace(RastanDcbView *c)
{
    c->face = ((int16_t)c->xtra1 < 0)
        ? RAST_CHIMERA_FACE_NEGATIVE
        : RAST_CHIMERA_FACE_POSITIVE;
}

void Rastan_ChimeraAdvanceLeapRise(RastanDcbView *c)
{
    for (;;)
    {
        uint16_t i = c->step1;
        if (i >= 5u)
        {
            c->action1 = RAST_CHIMERA_LEAP_FALL;
            c->step1 = 0;
            Rastan_ChimeraAdvanceLeapFall(c);
            return;
        }

        c->step1 = (uint16_t)(i + 1u);
        c->y = (int16_t)(c->y + kRiseY[i]);
        c->x = (int16_t)(c->x + 3 * (int16_t)c->xtra1);
        Rastan_ChimeraSyncFace(c);
        return;
    }
}

void Rastan_ChimeraAdvanceLeapFall(RastanDcbView *c)
{
    uint16_t i = c->step1;
    if (i >= 6u)
    {
        c->action1 = RAST_CHIMERA_GROUND_MOVE;
        c->step1 = 0;
        return;
    }

    c->step1 = (uint16_t)(i + 1u);
    c->y = (int16_t)(c->y + kFallY[i]);
    c->x = (int16_t)(c->x + 3 * (int16_t)c->xtra1);
}

void Rastan_ChimeraAdvanceLedgeStart(RastanDcbView *c)
{
    uint16_t i = c->step1;
    if (i >= 4u)
    {
        c->action1 = RAST_CHIMERA_LEDGE_FALL_CONTINUE;
        c->step1 = 0;
        return;
    }

    c->step1 = (uint16_t)(i + 1u);
    c->y = (int16_t)(c->y + kLedgeStartY[i]);
    c->x = (int16_t)(c->x + (int16_t)c->xtra1);
}

void Rastan_ChimeraAdvanceLedgeContinue(
    RastanDcbView *c, bool terrainContact, int16_t rawDp0E)
{
    if (terrainContact)
    {
        /*
         * $AB32..$AB3F:
         * CLC before SBC #$0014 means subtract 21, not 20.
         */
        uint16_t aligned = (uint16_t)(c->y + rawDp0E + 4);
        aligned &= 0xFFE0u;
        c->y = (int16_t)(aligned - 21u);
        c->action1 = RAST_CHIMERA_GROUND_MOVE;
        c->step1 = 0;
        return;
    }

    c->y = (int16_t)(c->y + 6);
}

void Rastan_ChimeraAdvanceStepSettle(RastanDcbView *c)
{
    uint16_t i = c->step1;

    if (i >= 4u)
    {
        c->action1 = RAST_CHIMERA_GROUND_MOVE;
        c->step1 = 0;
        return;
    }

    c->step1 = (uint16_t)(i + 1u);
    c->x = (int16_t)(c->x + (int16_t)c->xtra1);
    c->y = (int16_t)(c->y + kSettleY[i]);
}

void Rastan_ChimeraAdvanceStepUp(RastanDcbView *c)
{
    uint16_t i = c->step1;
    c->step1 = (uint16_t)(i + 1u);

    if (i == 4u)
    {
        c->step1 = 0;
        c->step2 = (uint16_t)(c->step2 - 1u);
        if (c->step2 == 0u)
        {
            c->action1 = RAST_CHIMERA_STEP_SETTLE;
            c->step1 = 0;
            Rastan_ChimeraAdvanceStepSettle(c);
            return;
        }
    }

    if (i > 4u)
        i = 4u;
    c->y = (int16_t)(c->y + kStepUpY[i]);
    Rastan_ChimeraSyncFace(c);
}

void Rastan_ChimeraApplyGroundQuery(
    RastanDcbView *c,
    RastanChimeraGroundQueryResult result,
    uint16_t auxCount)
{
    switch (result)
    {
    case RAST_CHIMERA_GROUND_REVERSE:
        c->xtra1 = (uint16_t)(-(int16_t)c->xtra1);
        Rastan_ChimeraSyncFace(c);
        break;

    case RAST_CHIMERA_GROUND_ADVANCE:
        c->x = (int16_t)(c->x + (int16_t)c->xtra1);
        break;

    case RAST_CHIMERA_GROUND_STEP_UP:
        c->action1 = RAST_CHIMERA_STEP_UP;
        c->step1 = 0;
        c->step2 = auxCount;
        Rastan_ChimeraAdvanceStepUp(c);
        break;

    case RAST_CHIMERA_GROUND_LEDGE_DROP:
        c->action1 = RAST_CHIMERA_LEDGE_FALL_START;
        c->step1 = 0;
        Rastan_ChimeraAdvanceLedgeStart(c);
        break;

    case RAST_CHIMERA_GROUND_LEAP:
    default:
        c->action1 = RAST_CHIMERA_LEAP_RISE;
        c->step1 = 0;
        Rastan_ChimeraAdvanceLeapRise(c);
        break;
    }
}

RastanShapeId Rastan_ChimeraAdvanceGroundAnimation(RastanDcbView *c)
{
    uint16_t old = c->step1;
    uint16_t i = old;

    c->step1 = (uint16_t)(old + 1u);
    if (old == 11u)
        c->step1 = 0;

    if (i > 11u)
        i = 11u;
    return kGroundShapes[i];
}

static RastanChimeraFireballSpawn make_spawn(
    const RastanDcbView *c, uint16_t variant)
{
    RastanChimeraFireballSpawn s;
    /* $AC56 reads FACE, not the movement delta. */
    const bool negative = ((int16_t)c->face >= 0);

    variant &= 4u;
    if (negative)
    {
        s.childAction1 = variant;
        s.xOffset = (int16_t)(-12 + (int16_t)variant);
    }
    else
    {
        s.childAction1 = (uint16_t)(variant | 2u);
        s.xOffset = (int16_t)(12 - (int16_t)variant);
    }
    s.yOffset = (variant != 0u) ? -18 : 0;
    return s;
}

RastanChimeraFrame Rastan_ChimeraAdvanceAttack(
    RastanDcbView *c, uint16_t fireballVariantRng)
{
    RastanChimeraFrame f = {0, false, {0, 0, 0}, false};

    if (c->action2 == 0u)
        return f;

    if (c->step2 == 18u)
    {
        c->step2 = 0;
        c->action2 = 0;
        c->action1 = RAST_CHIMERA_GROUND_MOVE;
        f.primaryShape = 0x0600;
        f.attackEnded = true;
        return f;
    }

    {
        uint16_t old = c->step2;
        c->step2 = (uint16_t)(old + 1u);
        f.primaryShape = kAttackShapes[old];

        if (old == RAST_CHIMERA_FIRE_STEP)
        {
            f.spawnFireball = true;
            f.fireball = make_spawn(c, fireballVariantRng & 4u);
        }
    }

    return f;
}

bool Rastan_ChimeraTryBeginAttack(
    RastanDcbView *c,
    int16_t playerX, int16_t playerY,
    uint16_t rngWord,
    RastanChimeraFrame *frameOut)
{
    if (c->action2 != 0u)
        return false;
    if (Rastan_ModularAttackDistance(playerX, c->x) >= 64u)
        return false;
    if (Rastan_ModularAttackDistance(playerY, c->y) >= 256u)
        return false;
    if ((rngWord & 0x000Fu) != 0u)
        return false;

    if ((uint16_t)playerX >= (uint16_t)c->x)
    {
        c->xtra1 = 1u;
        c->face = RAST_CHIMERA_FACE_POSITIVE;
    }
    else
    {
        c->xtra1 = 0xFFFFu;
        c->face = RAST_CHIMERA_FACE_NEGATIVE;
    }

    /* Shipping uses two INCs, so the active flag becomes 2 from zero. */
    c->action2 = (uint16_t)(c->action2 + 2u);
    c->step2 = 0;
    c->action1 = RAST_CHIMERA_FIREBALL_ATTACK;

    if (frameOut != 0)
        *frameOut = Rastan_ChimeraAdvanceAttack(c, 0u);
    return true;
}

static void convert_fireball_to_impact(RastanDcbView *f)
{
    f->type = RAST_SHARED_IMPACT_TYPE;
    f->step1 = 0;
}

RastanFireballFrame Rastan_ChimeraFireballAdvance(
    RastanDcbView *f, bool blocked, bool groundContact)
{
    RastanFireballFrame out = {0, false};

    if (f->action1 == 0x08u)
    {
        if (groundContact)
        {
            convert_fireball_to_impact(f);
            out.convertedToImpact = true;
            return out;
        }

        f->y = (int16_t)(f->y + 6);
        f->step1 = (uint16_t)((f->step1 ^ 2u) & 2u);
        out.shape = (f->step1 == 0u) ? 0x0611u : 0x0612u;
        return out;
    }

    if (f->action1 > 0x06u || (f->action1 & 1u) != 0u)
    {
        out.shape = 0;
        return out;
    }

    if (blocked)
    {
        convert_fireball_to_impact(f);
        out.convertedToImpact = true;
        return out;
    }

    {
        uint16_t i = f->step1 >> 1;
        uint16_t mode = f->action1 >> 1;

        if (i >= 20u)
            i = 19u;

        f->x = (int16_t)(f->x + kFireballX[mode][i]);
        f->y = (int16_t)(f->y + kFireballY[i]);
        out.shape = kFireballArcShapes[i];

        f->step1 = (uint16_t)(f->step1 + 2u);
        if (f->step1 >= 0x0028u)
        {
            f->action1 = 0x08u;
            f->step1 = 0;
        }
    }

    return out;
}

int16_t Rastan_ChimeraFireballCurrentDeltaX(
    const RastanDcbView *f)
{
    uint16_t i;
    uint16_t mode;

    if (f == 0 || f->action1 > 0x06u || (f->action1 & 1u) != 0u)
        return 0;

    i = f->step1 >> 1;
    if (i >= 20u)
        i = 19u;

    mode = f->action1 >> 1;
    return kFireballX[mode][i];
}


/* Released $A901 and $AE11: native type-$26 constructor. */
RastanDcbIndex Rastan_ChimeraConstruct(int16_t spawnX, int16_t incomingY, int16_t playerX)
{
    RastanDcbIndex d = Rastan_DcbAlloc(0x26u, spawnX, (int16_t)(incomingY - 20));
    if (d != RASTAN_DCB_INVALID_INDEX)
    {
        RastanDcbView v = Rastan_DcbRead(d);
        v.shapeSet = 2u;
        v.life = 48u;
        v.action1 = 2u;
        v.xtra1 = (uint16_t)playerX >= (uint16_t)spawnX ? 1u : 0xFFFFu;
        v.face = (uint16_t)playerX >= (uint16_t)spawnX ? 0x8000u : 0u;
        Rastan_DcbWrite(d, &v);
    }
    return d;
}
