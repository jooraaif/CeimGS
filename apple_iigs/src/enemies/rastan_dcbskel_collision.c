/*
 CeimGS - Goat Man and Skeleton collision

 Native body and attack collision records and hit outcomes.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbskel_collision.h"
#include <string.h>

const RastanCollisionBodyRecord g_rastanGoatBodyTemplate = {0, 0, -2, 3, -15, 28, 8, 4};
const RastanCollisionBodyRecord g_rastanSkeletonBodyTemplate = {0, 0, -3, 3, -15, 25, 8, 4};

const RastanCollisionSecondaryRecord g_rastanSkeletonAttackSecondary[2][9] =
{
    {
        {5, 19, -16, 1, 15, -10},
        {3, 7, 2, 7, 5, 7},
        {-23, -2, -10, -6, -23, -8},
        {-23, -2, -10, -6, -23, -8},
        {-23, -2, -10, -6, -23, -8},
        {3, 7, 2, 7, 5, 7},
        {5, 19, -16, 1, 15, -10},
        {5, 19, -16, 1, 15, -10},
        {5, 19, -16, 1, 15, -10}
    },
    {
        {-19, -5, -16, 1, -15, -10},
        {-7, -3, 2, 7, -5, 7},
        {2, 23, -10, -6, 23, -8},
        {2, 23, -10, -6, 23, -8},
        {2, 23, -10, -6, 23, -8},
        {-7, -3, 2, 7, -5, 7},
        {-19, -5, -16, 1, -15, -10},
        {-19, -5, -16, 1, -15, -10},
        {-19, -5, -16, 1, -15, -10}
    }
};

static RastanDcbskelCollisionOutcome eval(
    RastanDcbView *v, const RastanCollisionBodyRecord *templ,
    const RastanCollisionSecondaryRecord *sec, RastanCollisionInput *in)
{
    RastanDcbskelCollisionOutcome o;
    RastanCollisionBodyRecord b = *templ;

    memset(&o, 0, sizeof(o));
    b.originX = (uint16_t)v->x;
    b.originY = (uint16_t)v->y;
    in->targetType = v->type;
    in->targetTimer = v->timer;

    o.resultWord = Rastan_EvaluateCollision(&b, sec, in, &o.actions);

    {
        uint16_t dmg = o.resultWord & 0x00ffu;

        if (dmg)
        {
            if (dmg >= v->life)
            {
                v->life = (uint16_t)(v->life - dmg);
                o.killed = true;
            }
            else
            {
                v->life = (uint16_t)(v->life - dmg);
                o.survived = true;
            }
        }
    }

    return o;
}

RastanDcbskelCollisionOutcome Rastan_GoatBodyCollision(RastanDcbView *v, RastanCollisionInput *in)
{
    return eval(v, &g_rastanGoatBodyTemplate, &g_rastanDisabledSecondaryCollision, in);
}

RastanDcbskelCollisionOutcome Rastan_GoatAttackCollision(RastanDcbView *v, RastanCollisionInput *in)
{
    const RastanGoatRawAttackRecord *r = Rastan_GoatAttackRecord(v);
    RastanCollisionSecondaryRecord s;

    if (!r)
    {
        RastanDcbskelCollisionOutcome o;
        memset(&o, 0, sizeof(o));
        return o;
    }

    s.left = r->word[0];
    s.right = r->word[1];
    s.top = r->word[2];
    s.bottom = r->word[3];
    s.impactX = r->word[4];
    s.impactY = r->word[5];

    return eval(v, &g_rastanGoatBodyTemplate, &s, in);
}

RastanDcbskelCollisionOutcome Rastan_SkeletonBodyCollision(RastanDcbView *v, RastanCollisionInput *in)
{
    return eval(v, &g_rastanSkeletonBodyTemplate, &g_rastanDisabledSecondaryCollision, in);
}

RastanDcbskelCollisionOutcome Rastan_SkeletonAttackCollision(RastanDcbView *v, RastanCollisionInput *in)
{
    uint16_t f = v->step2, bank = ((int16_t)v->face < 0) ? 1u : 0u;

    if (f >= 9u)
    {
        RastanDcbskelCollisionOutcome o;
        memset(&o, 0, sizeof(o));
        return o;
    }

    return eval(v, &g_rastanSkeletonBodyTemplate, &g_rastanSkeletonAttackSecondary[bank][f], in);
}
