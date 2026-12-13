/*
 CeimGS - Dragon subordinate objects

 Native state and behavior of subordinate Dragon objects.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dragon_subordinates.h"

static const RastanDragonFireRenderPlan kRenderPlans[6][9] = {
    {
        {0xF360u,1u,{{0x1821u,16,0},{0x0000u,0,0}}},
        {0xF368u,1u,{{0x1822u,32,0},{0x0000u,0,0}}},
        {0xF370u,1u,{{0x1823u,40,0},{0x0000u,0,0}}},
        {0xF378u,2u,{{0x1824u,40,0},{0x1825u,56,0}}},
        {0xF386u,2u,{{0x1826u,40,0},{0x1827u,64,0}}},
        {0xF394u,2u,{{0x1828u,40,0},{0x1829u,64,0}}},
        {0xF3A2u,2u,{{0x182Au,56,0},{0x182Bu,72,0}}},
        {0xF3B0u,1u,{{0x182Cu,72,0},{0x0000u,0,0}}},
        {0xF3B8u,1u,{{0x182Du,72,0},{0x0000u,0,0}}},
    },
    {
        {0xF3D2u,1u,{{0x182Eu,16,-16},{0x0000u,0,0}}},
        {0xF3DAu,1u,{{0x182Fu,24,-16},{0x0000u,0,0}}},
        {0xF3E2u,1u,{{0x1830u,32,-16},{0x0000u,0,0}}},
        {0xF3EAu,1u,{{0x1831u,40,-32},{0x0000u,0,0}}},
        {0xF3F2u,2u,{{0x1832u,40,-32},{0x1833u,56,-32}}},
        {0xF400u,2u,{{0x1834u,40,-32},{0x1835u,64,-32}}},
        {0xF40Eu,1u,{{0x1836u,56,-32},{0x0000u,0,0}}},
        {0xF416u,1u,{{0x1837u,64,-32},{0x0000u,0,0}}},
        {0xF41Eu,1u,{{0x1838u,64,-48},{0x0000u,0,0}}},
    },
    {
        {0xF438u,1u,{{0x182Eu,16,-32},{0x0000u,0,0}}},
        {0xF440u,1u,{{0x182Fu,24,-36},{0x0000u,0,0}}},
        {0xF448u,1u,{{0x1830u,32,-36},{0x0000u,0,0}}},
        {0xF450u,1u,{{0x1831u,40,-52},{0x0000u,0,0}}},
        {0xF458u,2u,{{0x1832u,40,-52},{0x1833u,56,-52}}},
        {0xF466u,2u,{{0x1834u,40,-52},{0x1835u,64,-52}}},
        {0xF474u,1u,{{0x1836u,56,-52},{0x0000u,0,0}}},
        {0xF47Cu,1u,{{0x1837u,64,-52},{0x0000u,0,0}}},
        {0xF484u,1u,{{0x1838u,64,-68},{0x0000u,0,0}}},
    },
    {
        {0xF49Eu,1u,{{0x1839u,16,16},{0x0000u,0,0}}},
        {0xF4A6u,1u,{{0x183Au,24,32},{0x0000u,0,0}}},
        {0xF4AEu,1u,{{0x183Bu,32,32},{0x0000u,0,0}}},
        {0xF4B6u,1u,{{0x183Cu,40,32},{0x0000u,0,0}}},
        {0xF4BEu,2u,{{0x183Du,40,32},{0x183Eu,64,32}}},
        {0xF4CCu,2u,{{0x183Fu,40,32},{0x1840u,64,32}}},
        {0xF4DAu,1u,{{0x1841u,56,48},{0x0000u,0,0}}},
        {0xF4E2u,1u,{{0x1842u,64,48},{0x0000u,0,0}}},
        {0xF4EAu,1u,{{0x1843u,64,48},{0x0000u,0,0}}},
    },
    {
        {0xF504u,1u,{{0x1844u,16,32},{0x0000u,0,0}}},
        {0xF50Cu,1u,{{0x1845u,24,48},{0x0000u,0,0}}},
        {0xF514u,1u,{{0x1846u,24,48},{0x0000u,0,0}}},
        {0xF51Cu,1u,{{0x1847u,24,64},{0x0000u,0,0}}},
        {0xF524u,2u,{{0x1848u,32,64},{0x1849u,40,96}}},
        {0xF532u,2u,{{0x184Au,32,48},{0x184Bu,40,96}}},
        {0xF540u,1u,{{0x184Cu,40,80},{0x0000u,0,0}}},
        {0xF548u,1u,{{0x184Du,48,96},{0x0000u,0,0}}},
        {0xF550u,1u,{{0x184Eu,48,96},{0x0000u,0,0}}},
    },
    {
        {0xF56Au,1u,{{0x1844u,16,32},{0x0000u,0,0}}},
        {0xF572u,1u,{{0x1845u,24,48},{0x0000u,0,0}}},
        {0xF57Au,1u,{{0x1846u,24,48},{0x0000u,0,0}}},
        {0xF582u,1u,{{0x184Fu,32,64},{0x0000u,0,0}}},
        {0xF58Au,2u,{{0x1850u,24,64},{0x1851u,56,64}}},
        {0xF598u,2u,{{0x1852u,32,64},{0x1853u,56,64}}},
        {0xF5A6u,2u,{{0x182Au,56,67},{0x182Bu,72,67}}},
        {0xF5B4u,1u,{{0x182Cu,72,68},{0x0000u,0,0}}},
        {0xF5BCu,1u,{{0x182Du,72,75},{0x0000u,0,0}}},
    },
};

static const RastanDragonRect4 kGrowthRects[6][9] = {
    {
        {31,44,-24,-15},
        {31,44,-24,-15},
        {31,44,-24,-15},
        {34,57,-28,-12},
        {39,75,-27,-10},
        {39,75,-27,-10},
        {52,75,-27,-10},
        {64,75,-27,-10},
        {69,75,-27,-10},
    },
    {
        {30,37,-50,-40},
        {30,37,-50,-40},
        {30,37,-50,-40},
        {35,51,-58,-41},
        {37,66,-71,-42},
        {37,66,-71,-42},
        {52,68,-74,-53},
        {60,70,-77,-63},
        {65,71,-81,-67},
    },
    {
        {30,37,-50,-40},
        {30,37,-50,-40},
        {30,37,-50,-40},
        {35,51,-58,-41},
        {37,66,-71,-42},
        {37,66,-71,-42},
        {52,68,-74,-53},
        {60,70,-77,-63},
        {65,71,-81,-67},
    },
    {
        {25,39,2,14},
        {25,39,2,14},
        {25,39,2,14},
        {32,52,3,24},
        {35,69,7,36},
        {35,69,7,36},
        {50,70,17,39},
        {60,70,21,36},
        {65,71,23,39},
    },
    {
        {20,29,23,42},
        {20,29,23,42},
        {20,29,23,42},
        {22,39,28,65},
        {30,51,41,87},
        {30,51,41,87},
        {33,52,48,88},
        {40,51,66,89},
        {41,49,72,87},
    },
    {
        {20,29,23,42},
        {20,29,23,42},
        {20,29,23,42},
        {20,40,28,59},
        {18,70,33,59},
        {18,70,33,59},
        {18,70,33,59},
        {18,70,33,59},
        {18,70,33,59},
    },
};


const RastanDragonRect4 *Rastan_DragonFireGrowthRect(
    uint16_t growthCursor)
{
    return Rastan_DragonFireGrowthRectForFamily(0u, growthCursor);
}

const RastanDragonRect4 *Rastan_DragonFireGrowthRectForFamily(
    uint16_t trajectoryFamily,
    uint16_t growthCursor)
{
    if (trajectoryFamily >= 6u ||
        (growthCursor & 1u) != 0u || growthCursor > 0x10u)
        return 0;
    return &kGrowthRects[trajectoryFamily][growthCursor >> 1];
}

const RastanDragonFireRenderPlan *Rastan_DragonFireRenderPlanForFrame(
    uint16_t trajectoryFamily,
    uint16_t growthCursor)
{
    if (trajectoryFamily >= 6u ||
        (growthCursor & 1u) != 0u || growthCursor > 0x10u)
        return 0;
    return &kRenderPlans[trajectoryFamily][growthCursor >> 1];
}

RastanDragonFireWork Rastan_DragonBuildFireWork(
    const RastanDragonPrivate *dragon)
{
    RastanDragonFireWork w;
    const RastanDragonRect4 *r =
        Rastan_DragonFireGrowthRectForFamily(
            (uint16_t)(dragon->trajectoryFamily >> 1), dragon->fireGrowth);

    /* Retail $F2B4 indexes word-pointer tables with raw EC32 byte offsets. */
    w.baseX = dragon->fireOriginX;
    w.baseY = dragon->fireOriginY;
    if (r)
        w.rect = *r;
    else
        w.rect = (RastanDragonRect4){0, 0, 0, 0};
    w.damage = 0;
    w.secondary = 8;
    return w;
}

RastanDragonFireCollisionWork Rastan_DragonBuildFireCollisionWork(
    const RastanDragonPrivate *dragon)
{
    RastanDragonFireCollisionWork w;
    const RastanDragonRect4 *r =
        Rastan_DragonFireGrowthRectForFamily(
            (uint16_t)(dragon->trajectoryFamily >> 1), dragon->fireGrowth);

    w.baseX = dragon->fireOriginX;
    w.baseY = dragon->fireOriginY;
    w.damage = 0u;
    w.secondary = 8u;
    if (!r)
    {
        w.left = w.right = w.top = w.bottom = 0;
        return w;
    }

    /* $F2EC mirrors horizontal bounds using the CURRENT master FACE. */
    if ((int16_t)dragon->face < 0)
    {
        w.left = r->left;
        w.right = r->right;
    }
    else
    {
        w.left = (int16_t)-r->right;
        w.right = (int16_t)-r->left;
    }
    /* $F2D2/$F2DC add raw $FFD5 (-43) to vertical bounds. */
    w.top = (int16_t)(r->top - 43);
    w.bottom = (int16_t)(r->bottom - 43);
    return w;
}

bool Rastan_DragonFireRenderPiecePosition(
    const RastanDragonPrivate *dragon,
    const RastanDragonFireRenderPiece *piece,
    uint16_t *shape,
    int16_t *x,
    int16_t *y)
{
    int16_t dx;
    if (!dragon || !piece || !shape || !x || !y || piece->shape == 0u)
        return false;
    dx = (int16_t)(piece->xOffset + 8);
    if ((int16_t)dragon->fireFace >= 0)
        dx = (int16_t)-dx;
    *shape = (uint16_t)(piece->shape | dragon->fireFace);
    *x = (int16_t)(dragon->fireOriginX + dx);
    *y = (int16_t)(dragon->fireOriginY + piece->yOffset - 64);
    return true;
}

RastanDragonFireUpdate Rastan_DragonAdvanceFire(
    RastanDragonPrivate *dragon)
{
    dragon->fireGrowth = (uint16_t)(dragon->fireGrowth + 2u);
    if (dragon->fireGrowth < 0x12u)
        return RAST_DRAGON_FIRE_FRAME_ACTIVE;

    if (dragon->previousAction1 == RAST_DRAGON_TRACK_IDLE &&
        dragon->trajectoryFamily == 4u) {
        dragon->raw24 = 0;
        dragon->holdTimer = 18u;
        dragon->action1 = RAST_DRAGON_FIRE_HOLD;
        return RAST_DRAGON_FIRE_FINISHED_ENTER_HOLD;
    }

    /* $F323..$F33C restores the exact saved Action1 on ordinary finish. */
    dragon->action1 = dragon->previousAction1;
    return RAST_DRAGON_FIRE_FINISHED;
}

void Rastan_DragonDeathInit(
    RastanDragonDeathRuntime *death)
{
    death->releaseMasterTimer = 30u;
    death->lifeTimer = 40u;
}

RastanDragonDeathAdvance Rastan_DragonDeathAdvanceExact(
    RastanDragonDeathRuntime *death,
    bool globalAlternatingBitSet)
{
    RastanDragonDeathAdvance r = { false, false, false, 0u, 0u };

    /* $F75D: DEC $2D91,X is unconditional, including after the 30->0 event. */
    death->releaseMasterTimer =
        (uint16_t)(death->releaseMasterTimer - 1u);
    if (death->releaseMasterTimer == 0u)
        r.releaseMaster = true;

    /* $F76D: DEC $2D19,X is also unconditional. */
    death->lifeTimer = (uint16_t)(death->lifeTimer - 1u);
    if (death->lifeTimer == 0u)
    {
        r.finished = true;
    }
    else if (globalAlternatingBitSet)
    {
        /* $F772..$F775: DP $44 bit 0 gates the effect path. */
        r.spawnEffect = true;
    }

    r.releaseMasterTimer = death->releaseMasterTimer;
    r.lifeTimer = death->lifeTimer;
    return r;
}

RastanDragonDeathUpdate Rastan_DragonDeathTick(
    RastanDragonDeathRuntime *death,
    bool globalAlternatingBitSet)
{
    RastanDragonDeathAdvance r =
        Rastan_DragonDeathAdvanceExact(death, globalAlternatingBitSet);

    if (r.finished)
        return RAST_DRAGON_DEATH_FINISHED;
    if (r.spawnEffect)
        return RAST_DRAGON_DEATH_SPAWN_EFFECT;
    if (r.releaseMaster)
        return RAST_DRAGON_DEATH_RELEASE_MASTER;
    return RAST_DRAGON_DEATH_CONTINUE;
}

