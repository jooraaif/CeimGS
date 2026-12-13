/*
 CeimGS - Dragon death sequence

 Native dispatch of the Dragon defeat sequence.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dragon_death_scheduler.h"

#include <string.h>

#include "../effects/rastan_combat_effects.h"
#include "../progression/rastan_post_boss_runtime.h"

static RastanDragonDeathScheduledResult result0(
    RastanDragonDeathScheduledStatus status)
{
    RastanDragonDeathScheduledResult r;
    memset(&r, 0, sizeof(r));
    r.status = status;
    r.effectDcb = RASTAN_DCB_INVALID_INDEX;
    r.postBossDcb = RASTAN_DCB_INVALID_INDEX;
    return r;
}

static void trace_addr(
    RastanDragonDeathSchedulerContext *ctx, uint16_t address)
{
    if (ctx->trace)
        ctx->trace(address, ctx->traceUser);
}

static uint16_t next_rng(
    RastanDragonDeathSchedulerContext *ctx,
    RastanDragonDeathScheduledResult *r)
{
    ++r->rngCalls;
    return ctx->rngNext(ctx->rngUser);
}

static void frame_tail(RastanDragonDeathSchedulerContext *ctx)
{
    trace_addr(ctx, 0x33F7u);
    ctx->frameTail(ctx->frameTailUser);
}

static RastanDragonDeathScheduledStatus convert_effect_39e9(
    RastanDcbIndex effectDcb,
    uint16_t drawQueueSelector,
    RastanDragonDeathSchedulerContext *ctx,
    RastanDragonDeathScheduledResult *r)
{
    RastanDcbView effect = Rastan_DcbRead(effectDcb);

    trace_addr(ctx, 0x39E9u);
    r->effectWaveRequested = true;
    if (ctx->waveService)
        r->effectWaveSubmitted = ctx->waveService(
            effectDcb, 0x802Du, 0xFFFFu, 0xFF03u, ctx->waveUser);

    /* $39F8..$3A01: clear priority, rewrite to $06, clear STEP1. */
    effect.priority = 0u;
    effect.type = RAST_DCB_DESTRUCTION_EXPLOSION;
    effect.step1 = 0u;
    Rastan_DcbWrite(effectDcb, &effect);

    /* $3A04..$3A0F draws $0075 immediately but does NOT advance STEP1. */
    r->effectDrawSubmitted = ctx->draw(
        effectDcb, drawQueueSelector,
        g_rastanDestructionExplosionShapes[0],
        effect.x, effect.y, ctx->drawUser);
    return r->effectDrawSubmitted ?
        RAST_DRAGON_DEATH_SCHEDULED_EFFECT_SPAWNED :
        RAST_DRAGON_DEATH_SCHEDULED_DRAW_ERROR;
}

RastanDragonDeathScheduledResult Rastan_DragonDeathScheduledStep(
    RastanDcbIndex dcb,
    uint16_t drawQueueSelector,
    RastanDragonDeathSchedulerContext *ctx)
{
    RastanDragonDeathScheduledResult r =
        result0(RAST_DRAGON_DEATH_SCHEDULED_UNSUPPORTED);
    RastanDcbView owner;
    RastanDragonDeathRuntime death;
    RastanDragonDeathAdvance advance;
    bool gate;
    bool willRelease;

    if (!ctx || !ctx->dragon || !ctx->frameTail)
        return r;

    owner = Rastan_DcbRead(dcb);
    if (owner.type != RAST_DCB_DRAGON_DEATH)
        return r;

    gate = (ctx->rawDp44 & 1u) != 0u;
    willRelease = ((uint16_t)(owner.step2 - 1u) == 0u);

    /* Missing effect services are eligible for fallback only before the two
     * shipping DEC instructions have executed. */
    if (gate && (!ctx->rngNext || !ctx->draw))
        return r;

    if (willRelease)
    {
        RastanDcbView master;
        if (ctx->dragon->masterDcb == RASTAN_DCB_INVALID_INDEX)
            return result0(RAST_DRAGON_DEATH_SCHEDULED_INVALID_STATE);
        master = Rastan_DcbRead(ctx->dragon->masterDcb);
        if (master.type != RAST_DCB_DRAGON_MASTER)
            return result0(RAST_DRAGON_DEATH_SCHEDULED_INVALID_STATE);
    }

    trace_addr(ctx, RAST_DRAGON_DEATH_HANDLER_ADDR);

    /* $2D91/$2D19 are the retail state. A host mirror is secondary. */
    death.releaseMasterTimer = owner.step2;
    death.lifeTimer = owner.step1;
    advance = Rastan_DragonDeathAdvanceExact(&death, gate);
    owner.step2 = death.releaseMasterTimer;
    owner.step1 = death.lifeTimer;
    Rastan_DcbWrite(dcb, &owner);
    if (ctx->death)
        *ctx->death = death;

    if (advance.releaseMaster)
    {
        trace_addr(ctx, 0xF762u);
        Rastan_DcbFree(ctx->dragon->masterDcb);
        Rastan_DcbRawCounter6CDecrement();
        r.masterReleased = true;
    }

    if (advance.finished)
    {
        trace_addr(ctx, 0xF7B2u);
        /* Shipping calls $4520 before freeing the $7E owner. */
        r.postBossDcb = Rastan_PostBossDelaySpawn();
        Rastan_DcbFree(dcb);
        Rastan_DcbRawCounter6CDecrement();
        frame_tail(ctx);
        r.status = (r.postBossDcb == RASTAN_DCB_INVALID_INDEX) ?
            RAST_DRAGON_DEATH_SCHEDULED_POST_BOSS_ALLOC_ERROR :
            RAST_DRAGON_DEATH_SCHEDULED_FINISHED;
        return r;
    }

    if (advance.spawnEffect)
    {
        uint16_t rng1, rng2;
        uint16_t xJitter, yTerm;
        RastanDcbIndex effectDcb;
        uint16_t transientType;

        trace_addr(ctx, 0xF777u);
        rng1 = next_rng(ctx, &r);
        xJitter = (uint16_t)(rng1 & 0x001Fu);
        yTerm = (uint16_t)((rng1 >> 8) & 0x003Fu);
        rng2 = next_rng(ctx, &r);
        yTerm = (uint16_t)(yTerm + (rng2 & 0x001Fu));

        r.effectX = (int16_t)(owner.x + (int16_t)xJitter);
        r.effectY = (int16_t)(owner.y - (int16_t)yTerm);

        /* $F7A1 leaves A equal to spawnX while TAX prepares allocator X.
         * $3807 pops A/X/Y as type/X/Y. The transient type therefore equals
         * spawnX and is immediately overwritten by $39E9 before dispatch. */
        transientType = (uint16_t)r.effectX;
        trace_addr(ctx, 0xF7A9u);
        effectDcb = Rastan_DcbAlloc(transientType, r.effectX, r.effectY);
        r.effectDcb = effectDcb;
        if (effectDcb == RASTAN_DCB_INVALID_INDEX)
        {
            frame_tail(ctx);
            r.status = RAST_DRAGON_DEATH_SCHEDULED_ALLOC_ERROR;
            return r;
        }

        r.effectSpawned = true;
        r.status = convert_effect_39e9(
            effectDcb, drawQueueSelector, ctx, &r);
        frame_tail(ctx);
        return r;
    }

    r.status = RAST_DRAGON_DEATH_SCHEDULED_UPDATED;
    frame_tail(ctx);
    return r;
}
