/*
 CeimGS - Flame and ice hazards

 Reconstruct the native flame and ice object updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_flame_ice_runtime.h"

static const int16_t kLeftX0[7]  = {-8,-16,-32,-48,-48,-48,-48};
static const int16_t kLeftX1[7]  = {-1,-1,-1,-1,-18,-34,-41};
static const int16_t kRightX0[7] = {1,1,1,1,18,34,41};
static const int16_t kRightX1[7] = {8,16,32,48,48,48,48};
static const RastanShapeId kShatter[3] = {0x170F,0x1710,0x1711};

uint16_t Rastan_FlameBurstDelay(uint16_t rngWord)
{
    return (uint16_t)((rngWord & 0x000Fu) + 0x000Fu);
}

void Rastan_FlameBurstConstructFields(RastanDcbView *v, uint16_t rngWord)
{
    uint16_t delay = Rastan_FlameBurstDelay(rngWord);
    v->timer = 0x7FFFu;
    v->xtra1 = delay;
    v->step1 = delay;
    v->action1 = 0;
}

RastanFlameBurstPhase Rastan_FlameBurstAdvance(RastanDcbView *v)
{
    RastanFlameBurstPhase p = {0, 0, -4, 9, 0, 8, 0, false};

    if (v->action1 == 0u)
    {
        v->step1 = (uint16_t)(v->step1 - 1u);
        if (v->step1 == 0u)
            v->action1 = 2u;
        return p;
    }

    if (v->action1 == 2u)
    {
        uint16_t phase = (uint16_t)((v->step1 & 0xFFFEu) >> 1);
        bool rightBank = (v->face & 0x8000u) != 0u;
        if (phase > 6u)
            phase = 6u;

        p.phase = phase;
        p.active = true;
        p.x0 = rightBank ? kRightX0[phase] : kLeftX0[phase];
        p.x1 = rightBank ? kRightX1[phase] : kLeftX1[phase];

        v->step1 = (uint16_t)(v->step1 + 1u);
        if (v->step1 >= 0x000Eu)
        {
            v->action1 = 0;
            v->step1 = v->xtra1;
        }
    }

    return p;
}

void Rastan_IceEmitterConstructFields(RastanDcbView *v)
{
    /* $5CE6..$5CF4 */
    v->step1 = 5u;
    v->xtra1 = 5u;
}

bool Rastan_IceEmitterAdvance(RastanDcbView *v)
{
    /* $80E1: DEC; BPL exit.  Spawn only when signed result becomes negative. */
    v->step1 = (uint16_t)(v->step1 - 1u);
    if ((int16_t)v->step1 >= 0)
        return false;

    v->step1 = v->xtra1;
    return true;
}

int16_t Rastan_IceSpawnX(uint16_t rngWord)
{
    return (int16_t)((rngWord & 0x00FFu) + 0x0210u);
}

RastanIcicleStepResult Rastan_IcicleAdvanceFall(RastanDcbView *v)
{
    /* $8114 draws at the pre-move coordinates; then Y += 8. */
    v->y = (int16_t)(v->y + 8);
    if ((uint16_t)v->y < 0x0380u)
        return RAST_ICICLE_FALLING;

    v->step1 = 0;
    v->action1 = 2u;
    return RAST_ICICLE_ENTERED_SHATTER;
}

RastanShapeId Rastan_IcicleCurrentShatterShape(const RastanDcbView *v)
{
    uint16_t frame = (uint16_t)((v->step1 & 0x0006u) >> 1);
    if (frame > 2u)
        frame = 2u;
    return kShatter[frame];
}

RastanIcicleStepResult Rastan_IcicleAdvanceShatter(RastanDcbView *v)
{
    /* $8176: old STEP1 selects shape; increment; free when new STEP1 >= 6. */
    v->step1 = (uint16_t)(v->step1 + 1u);
    if (v->step1 >= 6u)
        return RAST_ICICLE_FREE;
    return RAST_ICICLE_SHATTERING;
}
