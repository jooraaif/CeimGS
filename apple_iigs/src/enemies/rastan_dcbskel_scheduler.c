/*
 CeimGS - Goat Man and Skeleton dispatch

 Coordinate native actor updates and collision services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbskel_scheduler.h"
#include "rastan_resident_range.h"
#include "rastan_dcbskel_enemies.h"
#include <string.h>

static const int16_t riseY[4]={-4,-3,-2,-1},fallY[4]={1,2,3,4},stepY[5]={-6,-6,-6,-6,-8},settleY[4]={-4,-2,-1,-1};
static const uint16_t skelSelector[9]={4,6,8,8,8,6,4,4,4};
static uint16_t rng(RastanDcbskelSchedulerContext *c)
{
    return c->rng ? c->rng(c->rngUser) : 0;
}

static bool prep(
    RastanDcbIndex d,
    const RastanDcbView *v,
    RastanDcbskelSchedulerContext *c,
    RastanCollisionInput *i)
{
    memset(i, 0, sizeof(*i));
    return c->prepareCollisionInput && c->prepareCollisionInput(d, v, i, c->collisionInputUser);
}

static void face_vx(RastanDcbView *v)
{
    v->face = ((int16_t)v->xtra1 < 0) ? 0 : 0x8000u;
}

static void a276(RastanDcbView *v, RastanDcbskelSchedulerContext *c)
{
    int32_t dx = (int32_t)(uint16_t)c->playerX - (uint16_t)v->x;
    if (dx >= -48 && dx < 48)
        v->face = dx >= 0 ? 0x8000u : 0;
    else
        face_vx(v);
    if ((rng(c) & 0x3fu) == 0)
    {
        if ((uint16_t)c->playerX >= (uint16_t)v->x)
        {
            v->xtra1 = 2;
            v->face = 0x8000;
        }
        else
        {
            v->xtra1 = 0xfffe;
            v->face = 0;
        }
    }
}

static RastanDcbskelScheduledResult finish_collision(
    RastanDcbIndex d,
    RastanDcbView *v,
    RastanDcbskelCollisionOutcome *o,
    uint16_t score,
    RastanDcbskelSchedulerContext *c)
{
    Rastan_CollisionImportTargetWrites(d, v, &o->actions);
    if (c->consumeCollisionResult)
        c->consumeCollisionResult(d, v, o->resultWord, &o->actions, c->collisionResultUser);
    if (o->killed)
    {
        Rastan_DcbWrite(d, v);
        if (c->killed)
            c->killed(d, score, c->killedUser);
        return RAST_DCBSKEL_KILLED;
    }
    if (o->survived)
    {
        /* $F4A4/$F6B7/$FBA1/$FC45/$FF1F store LIFE before hurt audio. */
        Rastan_DcbWrite(d, v);
        if (c->nonlethalHit)
            c->nonlethalHit(d, c->nonlethalUser);
    }
    return RAST_DCBSKEL_UPDATED;
}

static RastanDcbskelScheduledResult goat_body(
    RastanDcbIndex d,
    RastanDcbView *v,
    RastanDcbskelSchedulerContext *c)
{
    RastanCollisionInput i;
    RastanDcbskelCollisionOutcome o;
    if (Rastan_UnsignedCoordinateDistance(c->playerX, v->x) >= 0x100 || Rastan_UnsignedCoordinateDistance(c->playerY, v->y) >= 0x140)
    {
        if (c->offscreen)
            c->offscreen(d, c->offscreenUser);
        return RAST_DCBSKEL_OFFSCREEN;
    }
    if (!prep(d, v, c, &i))
        return RAST_DCBSKEL_UPDATED;
    o = Rastan_GoatBodyCollision(v, &i);
    return finish_collision(d, v, &o, 4, c);
}

static RastanDcbskelScheduledResult goat_attack(
    RastanDcbIndex d,
    RastanDcbView *v,
    RastanDcbskelSchedulerContext *c)
{
    RastanCollisionInput i;
    RastanDcbskelCollisionOutcome o;
    if (!prep(d, v, c, &i))
        return RAST_DCBSKEL_UPDATED;
    o = Rastan_GoatAttackCollision(v, &i);
    return finish_collision(d, v, &o, 4, c);
}

static void goat_render(
    RastanDcbIndex d,
    RastanShapeId attack,
    RastanShapeId base,
    RastanDcbView *v,
    RastanDcbskelSchedulerContext *c)
{
    if (c->submitComposite)
        c->submitComposite(d, attack, base, 0, v->face, v->x, v->y, c->compositeUser);
}

static RastanDcbskelScheduledResult goat_combat(
    RastanDcbIndex d,
    RastanDcbView *v,
    RastanDcbskelSchedulerContext *c)
{
    RastanDcbskelScheduledResult r;
    RastanShapeId sh;
    if (v->action2 == 0)
    {
        /* Optional admission only at a new native attack. Active poses are
         * never cancelled by a personality or a mode change. */
        if (c->allowAttack && Rastan_ModularAttackDistance(c->playerX, v->x) < 20u &&
            Rastan_ModularAttackDistance(c->playerY, v->y) < 50u &&
            !c->allowAttack(d, v, c->attackUser))
        {
            v->action1 = RAST_GOAT_GROUND_MOVE;
            goat_render(d, 0x0F00, 0x0F04, v, c);
            return RAST_DCBSKEL_UPDATED;
        }

        if (!Rastan_GoatTryBeginAttack(v, c->playerX, c->playerY))
        {
            goat_render(d, 0x0F00, 0x0F04, v, c);
            return RAST_DCBSKEL_UPDATED;
        }
    }
    if (Rastan_GoatFinishAttackIfComplete(v))
    {
        goat_render(d, 0x0F00, 0x0F04, v, c);
        return RAST_DCBSKEL_UPDATED;
    }
    sh = g_rastanGoatAttackShapes[v->step2];
    r = goat_attack(d, v, c);
    if (r != RAST_DCBSKEL_UPDATED)
        return r;
    v->step2++;
    goat_render(d, sh, 0x0F04, v, c);
    return r;
}

RastanDcbskelScheduledResult Rastan_GoatScheduledStep(RastanDcbIndex d, RastanDcbskelSchedulerContext *c)
{
    RastanDcbView v;
    unsigned guard = 0;
    if (!c || !c->terrainMemory)
        return RAST_DCBSKEL_UNSUPPORTED;
    v = Rastan_DcbRead(d);
    if (v.type != 0x4C)
        return RAST_DCBSKEL_UNSUPPORTED;
    while (++guard < 20)
    {
        RastanDcbskelScheduledResult cr;
        switch (v.action1)
        {
            case RAST_GOAT_COMBAT_DRAW:
                cr = goat_combat(d, &v, c);
                Rastan_DcbWrite(d, &v);
                return cr;
            case RAST_GOAT_GROUND_MOVE:
            {
                RastanTerrainProbeSetup s = Rastan_GoatTerrainSetup(&v);
                RastanGroundClassResult g = Rastan_DcbskelClassifyGround(&v, &s, c->terrainMemory);
                Rastan_GoatApplyGroundProbe(&v, (RastanGoatGroundProbeResult)g.a, g.y);
                if (g.a >= 2)
                    continue;
                cr = goat_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
                a276(&v, c);
                {
                    uint16_t old = v.step1;
                    v.step1 = (old == 7) ? 0 : (uint16_t)(old + 1);
                    RastanShapeId walk = g_rastanGoatWalkShapes[old & 7];
                    if (v.action2 == 0)
                    {
                        const bool inRange = Rastan_ModularAttackDistance(c->playerX, v.x) < 20u &&
                            Rastan_ModularAttackDistance(c->playerY, v.y) < 50u;
                        const bool admit = inRange ?
                            (!c->allowAttack || c->allowAttack(d, &v, c->attackUser)) :
                            (c->allowEarlyAttack && c->allowEarlyAttack(d, &v, c->attackUser));

                        if (!admit)
                        {
                            goat_render(d, 0x0F00, walk, &v, c);
                            Rastan_DcbWrite(d, &v);
                            return cr;
                        }
                    }
                    if (v.action2 == 0)
                    {
                        v.action2++;
                        v.step2 = 0;
                        v.action1 = RAST_GOAT_COMBAT_DRAW;
                    }
                    cr = goat_combat(d, &v, c);
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
            }
            case RAST_GOAT_LEAP_RISE:
                if (v.step1 >= 4)
                {
                    Rastan_GoatAdvanceLeapRise(&v);
                    continue;
                }
                cr = goat_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
                Rastan_GoatAdvanceLeapRise(&v);
                goat_render(d, 0x0F00, 0x0F04, &v, c);
                Rastan_DcbWrite(d, &v);
                return cr;
            case RAST_GOAT_LEAP_FALL:
                if (v.step1 >= 4)
                {
                    Rastan_GoatAdvanceLeapFall(&v);
                    continue;
                }
                cr = goat_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
                Rastan_GoatAdvanceLeapFall(&v);
                goat_render(d, 0x0F00, 0x0F04, &v, c);
                Rastan_DcbWrite(d, &v);
                return cr;
            case RAST_GOAT_LEDGE_FALL_START:
                if (v.step1 >= 4)
                {
                    Rastan_GoatAdvanceLedgeFallStart(&v);
                    continue;
                }
                cr = goat_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
                Rastan_GoatAdvanceLedgeFallStart(&v);
                goat_render(d, 0x0F00, 0x0F04, &v, c);
                Rastan_DcbWrite(d, &v);
                return cr;
            case RAST_GOAT_LEDGE_FALL:
            {
                RastanTerrainProbeSetup s = Rastan_GoatTerrainSetup(&v);
                RastanTerrain368CResult p = Rastan_DcbskelLandingProbe(&s, c->terrainMemory);
                if (p.carrySet)
                {
                    Rastan_GoatApplyLedgeGroundProbe(&v, true, 28);
                    continue;
                }
                cr = goat_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
                Rastan_GoatApplyLedgeGroundProbe(&v, false, 28);
                goat_render(d, 0x0F00, 0x0F04, &v, c);
                Rastan_DcbWrite(d, &v);
                return cr;
            }
            case RAST_GOAT_STEP_UP:
            {
                uint16_t before = v.action1;
                Rastan_GoatAdvanceStepUp(&v);
                if (before != v.action1)
                    continue;
                cr = goat_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
                goat_render(d, 0x0F00, 0x0F04, &v, c);
                Rastan_DcbWrite(d, &v);
                return cr;
            }
            case RAST_GOAT_STEP_SETTLE:
            {
                uint16_t before = v.action1;
                Rastan_GoatAdvanceStepSettle(&v);
                if (before != v.action1)
                    continue;
                cr = goat_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
                goat_render(d, 0x0F00, 0x0F04, &v, c);
                Rastan_DcbWrite(d, &v);
                return cr;
            }
            default:
                return RAST_DCBSKEL_UNSUPPORTED;
        }
    }
    return RAST_DCBSKEL_UNSUPPORTED;
}

static void skel_composite(
    RastanDcbIndex d,
    RastanShapeId primary,
    uint16_t sel,
    RastanDcbView *v,
    RastanDcbskelSchedulerContext *c)
{
    RastanShapeId mid = 0, tail = 0;
    switch (sel)
    {
        case 0:
            mid = 0x1305;
            tail = 0x1306;
            break;
        case 4:
            mid = 0x1308;
            tail = 0x1309;
            break;
        case 6:
            mid = 0x1308;
            tail = 0x130A;
            break;
        case 8:
            mid = 0;
            tail = 0x130B;
            break;
        default:
            break;
    }
    if (c->submitComposite)
        c->submitComposite(d, primary, mid, tail, v->face, v->x, v->y, c->compositeUser);
}

static void skel_sink_render(RastanDcbIndex d, RastanDcbView *v, RastanDcbskelSchedulerContext *c)
{
    int16_t y = (int16_t)(v->y + 2*(int16_t)v->step2 - 21);
    /* Retail FA79 starts Y=$18, reads FAA0+Y, then DEY/DEY until
     * Y==STEP2. The ascending C slice array is already head-to-feet:
     * always start with its HEAD and reduce the number of lower slices. */
    uint16_t count = (uint16_t)((24u - v->step2) / 2u);
    for (uint16_t i = 0u; i < count; ++i)
    {
        if (c->submitShape)
            c->submitShape(d, g_rastanSkeletonSinkSlices[i], v->x, y, v->face, c->shapeUser);
        y = (int16_t)(y + 4);
    }
}

static RastanDcbskelScheduledResult skel_body(
    RastanDcbIndex d,
    RastanDcbView *v,
    RastanDcbskelSchedulerContext *c)
{
    RastanCollisionInput i;
    RastanDcbskelCollisionOutcome o;
    if (Rastan_UnsignedCoordinateDistance(c->playerX, v->x) >= 0x100 || Rastan_UnsignedCoordinateDistance(c->playerY, v->y) >= 0x140)
    {
        if (c->offscreen)
            c->offscreen(d, c->offscreenUser);
        return RAST_DCBSKEL_OFFSCREEN;
    }
    if (!prep(d, v, c, &i))
        return RAST_DCBSKEL_UPDATED;
    o = Rastan_SkeletonBodyCollision(v, &i);
    {
        RastanDcbskelScheduledResult r = finish_collision(d, v, &o, 4, c);
        if (r == RAST_DCBSKEL_UPDATED && o.survived && v->action1 < 3 && ((rng(c) & 1u) != 0))
        {
            v->xtra1 = (uint16_t)(-(int16_t)v->xtra1);
            /* $FF56 writes $30D9,X (XTRA3), not $3151. */
            v->xtra3 = 8;
        }
        return r;
    }
}

static bool skel_enter_sink(RastanDcbView *v, RastanDcbskelSchedulerContext *c)
{
    Rastan_SkeletonEnterSink(v, rng(c));
    return true;
}

static RastanDcbskelScheduledResult skel_attack_collision(
    RastanDcbIndex d,
    RastanDcbView *v,
    uint16_t score,
    RastanDcbskelSchedulerContext *c,
    bool *sink)
{
    RastanCollisionInput i;
    RastanDcbskelCollisionOutcome o;
    *sink = false;
    if (!prep(d, v, c, &i))
        return RAST_DCBSKEL_UPDATED;
    o = Rastan_SkeletonAttackCollision(v, &i);
    {
        RastanDcbskelScheduledResult r = finish_collision(d, v, &o, score, c);
        if (r == RAST_DCBSKEL_UPDATED && o.survived && v->action1 < 3 && v->action2 < 3 && ((rng(c) & 1u) != 0))
        {
            /* $FFDA CMP DP06: normal ACT2=2 cannot equal the camera's 160-byte displacement word; ACT2=6 fails the earlier gate. Do not invent a low-attack correction. */
            skel_enter_sink(v, c);
            *sink = true;
        }
        return r;
    }
}

static bool skel_clear_jump(RastanDcbView *v, RastanDcbskelSchedulerContext *c)
{
    /* $FCD9 calls $FF84 then $37B1, with the unshifted DCB origin
     * and clearance scratch (-14,25,-2,3). $3750 is horizontal. */
    RastanTerrainProbeSetup s = {v->x, v->y, -14, 25, -2, 3};
    return Rastan_TerrainProbe37B1(&s, -32, c->terrainMemory) == -32;
}

static RastanDcbskelScheduledResult skel_combat(
    RastanDcbIndex d,
    RastanDcbView *v,
    RastanShapeId base,
    RastanDcbskelSchedulerContext *c)
{
    bool sink = false;
    RastanDcbskelScheduledResult cr;
    uint16_t old, sel;
    if (v->action2 == 0)
    {
        if (Rastan_ModularAttackDistance(c->playerX, v->x) >= 26 || Rastan_ModularAttackDistance(c->playerY, v->y) >= 50)
        {
            if (c->allowEarlyAttack && c->allowEarlyAttack(d, v, c->attackUser))
            {
                v->action2 = 2;
                v->step2 = 0;
                v->action1 = 0;
                base = 0x1300;
            }
            else
            {
                skel_composite(d, base, 0, v, c);
                return RAST_DCBSKEL_UPDATED;
            }
        }
        else
        {
            if (c->allowAttack && !c->allowAttack(d, v, c->attackUser))
            {
                skel_composite(d, base, 0, v, c);
                return RAST_DCBSKEL_UPDATED;
            }
            switch ((rng(c) & 0x000eu) >> 1)
            {
                case 0:
                    if (v->action1 < 3)
                    {
                        skel_enter_sink(v, c);
                        skel_sink_render(d, v, c);
                        (void)Rastan_SkeletonAdvanceSink(v);
                        return RAST_DCBSKEL_UPDATED;
                    }
                    v->action2 = 2;
                    v->step2 = 0;
                    v->action1 = 0;
                    base = 0x1300;
                    break;
                case 1:
                case 6:
                    v->action2 = 2;
                    v->step2 = 0;
                    v->action1 = 0;
                    base = 0x1300;
                    break;
                case 2:
                    v->action2 = 6;
                    v->step2 = 0;
                    v->action1 = 0;
                    v->y += 9;
                    base = 0x1303;
                    break;
                case 3:
                case 5:
                    skel_composite(d, base, 0, v, c);
                    return RAST_DCBSKEL_UPDATED;
                case 4:
                    if (skel_clear_jump(v, c))
                    {
                        v->action2 = 4;
                        v->step2 = 0;
                        v->action1 = 0x10;
                        base = 0x1304;
                    }
                    else
                    {
                        v->action2 = 6;
                        v->step2 = 0;
                        v->action1 = 0;
                        v->y += 9;
                        base = 0x1303;
                    }
                    break;
                case 7:
                    skel_enter_sink(v, c);
                    skel_sink_render(d, v, c);
                    (void)Rastan_SkeletonAdvanceSink(v);
                    return RAST_DCBSKEL_UPDATED;
            }
        }
    }
    old = v->step2;
    if (v->action2 == 2 && old == 6)
    {
        v->step2 = 0;
        v->action2 = 0;
        v->action1 = 2;
        skel_composite(d, 0x1300, 0, v, c);
        return RAST_DCBSKEL_UPDATED;
    }
    if (v->action2 == 4 && old == 9)
    {
        v->step2 = 0;
        v->action2 = 0;
        v->action1 = 2;
        skel_composite(d, 0x1300, 0, v, c);
        return RAST_DCBSKEL_UPDATED;
    }
    if (v->action2 == 6 && old == 8)
    {
        v->y -= 9;
        v->step2 = 0;
        v->action2 = 0;
        v->action1 = 2;
        skel_composite(d, 0x1300, 0, v, c);
        return RAST_DCBSKEL_UPDATED;
    }
    if (v->action2 == 4)
    {
        v->y = (int16_t)(v->y + g_rastanSkeletonJumpAttackY[old]);
        base = 0x1304;
    }
    else if (v->action2 == 6)
        base = 0x1303;
    else
        base = 0x1300;
    cr = skel_attack_collision(d, v, v->action2 == 6 ? 4 : 9, c, &sink);
    if (cr != RAST_DCBSKEL_UPDATED)
        return cr;
    if (sink)
    {
        skel_sink_render(d, v, c);
        (void)Rastan_SkeletonAdvanceSink(v);
        return cr;
    }
    sel = skelSelector[old];
    v->step2 = (uint16_t)(old + 1);
    skel_composite(d, base, sel, v, c);
    return cr;
}

RastanDcbskelScheduledResult Rastan_SkeletonScheduledStep(RastanDcbIndex d, RastanDcbskelSchedulerContext *c)
{
    RastanDcbView v;
    unsigned guard = 0;
    if (!c || !c->terrainMemory)
        return RAST_DCBSKEL_UNSUPPORTED;
    v = Rastan_DcbRead(d);
    if (v.type != 0x62)
        return RAST_DCBSKEL_UNSUPPORTED;
    while (++guard < 20)
    {
        RastanDcbskelScheduledResult cr;
        switch (v.action1)
        {
            case RAST_SKEL_GROUND_SINK:
                Rastan_SkeletonFacePlayer(&v, c->playerX);
                skel_sink_render(d, &v, c);
                (void)Rastan_SkeletonAdvanceSink(&v);
                Rastan_DcbWrite(d, &v);
                return RAST_DCBSKEL_UPDATED;
            case RAST_SKEL_COMBAT_DRAW:
            case RAST_SKEL_COMBAT_DRAW_ALIAS:
                cr = skel_combat(d, &v, 0x1300, c);
                Rastan_DcbWrite(d, &v);
                return cr;
            case RAST_SKEL_GROUND_MOVE:
            {
                RastanTerrainProbeSetup s = Rastan_SkeletonTerrainSetup(&v);
                RastanGroundClassResult g = Rastan_DcbskelClassifyGround(&v, &s, c->terrainMemory);
                switch (g.a)
                {
                    case 0:
                        v.xtra1 = (uint16_t)(-(int16_t)v.xtra1);
                        face_vx(&v);
                        break;
                    case 1:
                        v.x = (int16_t)(v.x + (int16_t)v.xtra1);
                        break;
                    case 2:
                        v.action1 = 0x0c;
                        v.step1 = 0;
                        v.step2 = g.y;
                        continue;
                    case 3:
                        v.action1 = 0x08;
                        v.step1 = 0;
                        continue;
                    case 4:
                        v.action1 = 0x04;
                        v.step1 = 0;
                        continue;
                }
                cr = skel_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
                a276(&v, c);
                {
                    uint16_t old = v.step1;
                    v.step1 = old == 7 ? 0 : (uint16_t)(old + 1);
                    cr = skel_combat(d, &v, g_rastanSkeletonWalkShapes[old & 7], c);
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
            }
            case RAST_SKEL_LEAP_RISE:
                if (v.step1 >= 4)
                {
                    v.action1 = 6;
                    v.step1 = 0;
                    continue;
                }
                cr = skel_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
            {
                uint16_t i = v.step1++;
                v.y = (int16_t)(v.y + riseY[i]);
                v.x = (int16_t)(v.x + 2*(int16_t)v.xtra1);
                face_vx(&v);
                skel_composite(d, 0x1304, 0, &v, c);
            }
                Rastan_DcbWrite(d, &v);
                return cr;
            case RAST_SKEL_LEAP_FALL:
                if (v.step1 >= 4)
                {
                    v.action1 = 2;
                    v.step1 = 0;
                    continue;
                }
                cr = skel_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
            {
                uint16_t i = v.step1++;
                v.y = (int16_t)(v.y + fallY[i]);
                v.x = (int16_t)(v.x + 2*(int16_t)v.xtra1);
                skel_composite(d, 0x1304, 0, &v, c);
            }
                Rastan_DcbWrite(d, &v);
                return cr;
            case RAST_SKEL_LEDGE_FALL_START:
                if (v.step1 >= 4)
                {
                    v.action1 = 0x0a;
                    v.step1 = 0;
                    continue;
                }
                cr = skel_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
            {
                uint16_t i = v.step1++;
                v.y = (int16_t)(v.y + fallY[i]);
                v.x = (int16_t)(v.x + (int16_t)v.xtra1);
                skel_composite(d, 0x1304, 0, &v, c);
            }
                Rastan_DcbWrite(d, &v);
                return cr;
            case RAST_SKEL_LEDGE_FALL:
            {
                RastanTerrainProbeSetup s = Rastan_SkeletonTerrainSetup(&v);
                RastanTerrain368CResult p = Rastan_DcbskelLandingProbe(&s, c->terrainMemory);
                if (p.carrySet)
                {
                    v.action1 = 2;
                    v.step1 = 0;
                    v.y = (int16_t)((((uint16_t)(v.y + 26 + 4)) & 0xffe0u)-27u);
                    continue;
                }
                cr = skel_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
                v.y += 6;
                skel_composite(d, 0x1304, 0, &v, c);
                Rastan_DcbWrite(d, &v);
                return cr;
            }
            case RAST_SKEL_STEP_UP:
            {
                uint16_t i = v.step1++;
                if (i >= 4)
                {
                    v.step1 = 0;
                    if (--v.step2 == 0)
                    {
                        v.action1 = 0x0e;
                        continue;
                    }
                    i = 4;
                }
                v.y = (int16_t)(v.y + stepY[i]);
                face_vx(&v);
                cr = skel_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
                skel_composite(d, 0x1304, 0, &v, c);
                Rastan_DcbWrite(d, &v);
                return cr;
            }
            case RAST_SKEL_STEP_SETTLE:
            {
                uint16_t i = v.step1++;
                if (i >= 4)
                {
                    v.action1 = 2;
                    v.step1 = 0;
                    continue;
                }
                v.x = (int16_t)(v.x + (int16_t)v.xtra1);
                v.y = (int16_t)(v.y + settleY[i]);
                cr = skel_body(d, &v, c);
                if (cr != RAST_DCBSKEL_UPDATED)
                {
                    Rastan_DcbWrite(d, &v);
                    return cr;
                }
                skel_composite(d, 0x1304, 0, &v, c);
                Rastan_DcbWrite(d, &v);
                return cr;
            }
            default:
                return RAST_DCBSKEL_UNSUPPORTED;
        }
    }
    return RAST_DCBSKEL_UNSUPPORTED;
}
