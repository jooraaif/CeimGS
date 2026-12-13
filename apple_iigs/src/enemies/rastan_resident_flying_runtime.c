/*
 CeimGS - Resident flying enemy runtime

 Native flight and attack state updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_resident_flying_runtime.h"

/* $B8E2/$B92D and $BE20/$BE6B compare the OLD STEP1, then
 * select that same old index. The terminal table entry is drawn. */
static const uint16_t kWingedAnimSelectors[11] = {
    0,0,2,2,4,4,6,6,4,4,2
};

static const uint16_t kBatAnimSelectors[8] = {
    0,0,2,2,4,4,2,2
};

static const uint16_t kPestShapes[16] = {
    0x0094,0x0095,0x0096,0x0095,
    0x0091,0x0092,0x0093,0x0092,
    0x0E13,0x0E14,0x0E13,0x0E14,
    0x0094,0x0095,0x0096,0x0095
};

static void set_direction_to_player(RastanDcbView *v, int16_t playerX)
{
    if ((uint16_t)playerX >= (uint16_t)v->x)
    {
        v->xtra1 = 2u;
        v->face = 0x8000u;
    }
    else
    {
        v->xtra1 = (uint16_t)(int16_t)-2;
        v->face = 0;
    }
}

RastanDcbIndex Rastan_PursuitFlyerConstruct(
    RastanPursuitFlyerKind kind,
    int16_t spawnX,
    int16_t spawnY,
    int16_t playerX)
{
    const uint16_t type =
        (kind == RAST_PURSUIT_FLYER_WINGED_MAN)
            ? RAST_WINGED_MAN_TYPE
            : RAST_BAT_TYPE;
    const uint16_t life =
        (kind == RAST_PURSUIT_FLYER_WINGED_MAN)
            ? RAST_WINGED_MAN_LIFE
            : RAST_BAT_LIFE;

    /*
     * $B835/$BD7F: neither constructor performs a local Y pre-adjustment
     * before allocator $3807.
     */
    RastanDcbIndex dcb = Rastan_DcbAlloc(type, spawnX, spawnY);
    RastanDcbView v = Rastan_DcbRead(dcb);

    v.shapeSet = 2;
    v.life = life;
    v.action1 = RAST_FLYING_FINE_PURSUIT;
    v.step1 = 0;

    if (kind == RAST_PURSUIT_FLYER_WINGED_MAN)
    {
        v.timer = 0;
        v.action2 = 0;
        v.step2 = 0;
    }

    set_direction_to_player(&v, playerX);
    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

void Rastan_PursuitFlyerAdvanceFastMotion(
    RastanDcbView *flyer,
    int16_t playerY)
{
    uint16_t firstCompare;
    uint16_t secondCompare;

    /*
     * Exact local arithmetic at $B87F/$BDBD:
     * X += XTRA1 twice.
     */
    flyer->x = (int16_t)(
        flyer->x + 2 * (int16_t)flyer->xtra1);

    /*
     * Preserve the 65816 comparison/ADC behavior literally.
     *
     * A = Y + 28
     * CMP playerY
     * if A < playerY: Y += 4
     * else:
     *   ADC #20 with carry still set => A += 21
     *   if wrapped/less than playerY: Y -= 4
     *
     * In normal on-screen ranges the second branch acts as a dead zone;
     * retaining 16-bit wrap keeps the shipping edge behavior without
     * replacing it with a guessed symmetric steering rule.
     */
    firstCompare = (uint16_t)((uint16_t)flyer->y + 28u);

    if (firstCompare < (uint16_t)playerY)
    {
        flyer->y = (int16_t)(flyer->y + 4);
    }
    else
    {
        secondCompare = (uint16_t)(firstCompare + 21u);
        if (secondCompare < (uint16_t)playerY)
            flyer->y = (int16_t)(flyer->y - 4);
    }

}

void Rastan_PursuitFlyerAdvanceFastCounter(RastanDcbView *flyer)
{
    /* $B8CD/$BE0B: after the surviving body query, compare OLD
     * XTRA2 to 32. The terminal update still uses the fast path. */
    const uint16_t old = flyer->xtra2;
    flyer->xtra2 = (uint16_t)(old + 1u);
    if (old == 32u)
    {
        flyer->action1 = RAST_FLYING_FINE_PURSUIT;
        flyer->xtra2 = 0u;
    }
}

void Rastan_PursuitFlyerAdvanceFast(
    RastanDcbView *flyer, int16_t playerY)
{
    Rastan_PursuitFlyerAdvanceFastMotion(flyer, playerY);
    Rastan_PursuitFlyerAdvanceFastCounter(flyer);
}

void Rastan_PursuitFlyerAdvanceFine(
    RastanDcbView *flyer,
    int16_t playerY)
{
    uint16_t targetLine;

    flyer->x = (int16_t)(
        flyer->x + (int16_t)flyer->xtra1);

    /*
     * $B8F7/$BE35:
     * compare Y+60 with player Y and move by exactly one toward that line.
     */
    targetLine = (uint16_t)((uint16_t)flyer->y + 60u);

    if (targetLine < (uint16_t)playerY)
        flyer->y = (int16_t)(flyer->y + 1);
    else if (targetLine > (uint16_t)playerY)
        flyer->y = (int16_t)(flyer->y - 1);
}

uint16_t Rastan_PursuitFlyerAdvanceAnimation(
    RastanDcbView *flyer,
    RastanPursuitFlyerKind kind)
{
    uint16_t i = flyer->step1;

    flyer->step1 = (uint16_t)(i + 1u);

    if (kind == RAST_PURSUIT_FLYER_WINGED_MAN)
    {
        if (i == 10u)
            flyer->step1 = 0;
        return kWingedAnimSelectors[i % 11u];
    }

    if (i == 7u)
        flyer->step1 = 0;
    return kBatAnimSelectors[i % 8u];
}

RastanPursuitHitOutcome Rastan_PursuitFlyerApplyDamage(
    RastanDcbView *flyer,
    uint16_t collisionReturn)
{
    uint16_t damage = collisionReturn & 0x00FFu;
    uint16_t oldLife;

    if (damage == 0u)
        return RAST_PURSUIT_HIT_NONE;

    /*
     * Shared hit routines $BD1D/$C213 subtract the accepted low-byte
     * collision value from DCB life.
     */
    oldLife = flyer->life;
    flyer->life = (uint16_t)(oldLife - damage);

    if (damage >= oldLife)
        return RAST_PURSUIT_HIT_KILLED;

    return RAST_PURSUIT_HIT_SURVIVED;
}

uint16_t Rastan_PursuitFlyerKillScoreUnits(void)
{
    return 5u;
}


uint16_t Rastan_PestVariant18Mask(uint16_t rawDpBA)
{
    /*
     * `$C4F8`: starts A=1 and repeats ASL/ORA #1 exactly rawDpBA times.
     * rawDpBA==0 leaves mask 1.
     */
    uint16_t mask = 1u;

    while (rawDpBA != 0u)
    {
        mask = (uint16_t)((mask << 1) | 1u);
        --rawDpBA;
    }

    return mask;
}

uint16_t Rastan_PestRandomSpeedMagnitudeMasked(
    uint16_t rngWord,
    uint16_t rngMask)
{
    /*
     * `$C510`: AND immediate mask (normally 3, temporarily self-modified
     * for variant $18), then +3, then LSR.
     */
    return (uint16_t)(((rngWord & rngMask) + 3u) >> 1);
}

RastanPestReseedPolicy Rastan_PestChooseReseedPolicy(
    uint16_t rngWord)
{
    /*
     * `$C3D1`: RNG & $000E indexes eight entries:
     *   0,1,4,5 -> $C3F4 bounds policy
     *   2,3     -> $C425 player-relative policy
     *   6,7     -> $C456 random-sign policy
     */
    switch ((rngWord & 0x000Eu) >> 1)
    {
    case 2:
    case 3:
        return RAST_PEST_RESEED_PLAYER;
    case 6:
    case 7:
        return RAST_PEST_RESEED_RANDOM_SIGNS;
    default:
        return RAST_PEST_RESEED_BOUNDS;
    }
}

static void negate16(int16_t *v)
{
    *v = (int16_t)-*v;
}

void Rastan_PestApplyReseedPolicy(
    RastanDcbView *pest,
    RastanPestMotion *motion,
    RastanPestReseedPolicy policy,
    const RastanPestReseedContext *ctx,
    uint16_t signRngWord)
{
    /*
     * All three policies begin with FACE $8000 and clear it when the
     * horizontal component is negated.
     */
    pest->face = 0x8000u;

    switch (policy)
    {
    case RAST_PEST_RESEED_BOUNDS:
        /*
         * `$C3F4`: compare current X/Y to constructor-supplied raw bounds.
         */
        if ((uint16_t)pest->x >= (uint16_t)ctx->boundX)
        {
            negate16(&motion->vx);
            pest->face = 0;
        }
        if ((uint16_t)pest->y >= (uint16_t)ctx->boundY)
            negate16(&motion->vy);
        break;

    case RAST_PEST_RESEED_PLAYER:
        /*
         * `$C425`: same structure, but compares against fixed player X/Y.
         */
        if ((uint16_t)pest->x >= (uint16_t)ctx->playerX)
        {
            negate16(&motion->vx);
            pest->face = 0;
        }
        if ((uint16_t)pest->y >= (uint16_t)ctx->playerY)
            negate16(&motion->vy);
        break;

    case RAST_PEST_RESEED_RANDOM_SIGNS:
        /*
         * `$C456`: first ASL exposes original RNG bit 15, second ASL
         * exposes original bit 14.
         */
        if ((signRngWord & 0x8000u) != 0u)
        {
            negate16(&motion->vx);
            pest->face = 0;
        }
        if ((signRngWord & 0x4000u) != 0u)
            negate16(&motion->vy);
        break;
    }
}

uint16_t Rastan_PestRandomSpeedMagnitude(uint16_t rngWord)
{
    /*
     * Normal $C4E7 path:
     * ((RNG & 3) + 3) >> 1 => 1,2,2,3.
     *
     * Variant $18 can self-modify the immediate RNG mask before entering
     * this arithmetic; that special mask remains an explicit integration
     * input rather than being assigned a species name here.
     */
    return Rastan_PestRandomSpeedMagnitudeMasked(rngWord, 3u);
}

uint16_t Rastan_PestRandomPhaseTicks(uint16_t rngWord)
{
    /* $C33D: (RNG & 7) + 2. */
    return (uint16_t)((rngWord & 7u) + 2u);
}

void Rastan_PestEnterActive(
    RastanDcbView *pest,
    RastanPestMotion *motion,
    int16_t vx,
    int16_t vy,
    uint16_t rngWord)
{
    motion->vx = vx;
    motion->vy = vy;
    motion->phaseTicks = Rastan_PestRandomPhaseTicks(rngWord);
    pest->action1 = 0x02u;
}

void Rastan_PestRefreshLinkedBounds(
    RastanDcbView *pest,
    RastanPestMotion *motion)
{
    uint16_t link;
    RastanDcbIndex target;
    uint16_t expectedType;
    RastanDcbView targetView;

    if (pest == 0 || motion == 0)
        return;

    /* STEP2 packs a native DCB offset in its low byte and the expected
     * target type in its high byte. A matching slot number alone does
     * not establish that the linked actor is still present. */
    link = pest->step2;
    target = (RastanDcbIndex)(link & 0x00FFu);
    expectedType = (link >> 8) & 0x00FFu;

    if (target != 0u)
    {
        targetView = Rastan_DcbRead(target);
        if (targetView.type != expectedType)
        {
            pest->step2 = 0u;
            target = 0u;
        }
    }
    else
    {
        /* $C523 BEQ $C538: only a link already zero on entry doubles.
         * Stale nonzero link clears STEP2 and BRA $C53E past both ASLs. */
        motion->vx = (int16_t)((uint16_t)motion->vx << 1);
        motion->vy = (int16_t)((uint16_t)motion->vy << 1);
    }

    targetView = Rastan_DcbRead(target);
    pest->xtra1 = (uint16_t)targetView.x;
    pest->xtra2 = (uint16_t)targetView.y;
}

bool Rastan_PestAdvanceActive(
    RastanDcbView *pest,
    RastanPestMotion *motion)
{
    /* A pest follows its selected velocity for a short phase, then
     * returns to the reseed state. Negative wrapped positions clamp
     * at zero; they are not reflected as if hitting a physical wall. */
    const uint16_t nx = (uint16_t)((uint16_t)pest->x + (uint16_t)motion->vx);
    const uint16_t ny = (uint16_t)((uint16_t)pest->y + (uint16_t)motion->vy);

    /* $C4BE..$C4DC: BPL observes bit 15 of the wrapped ADC result. */
    pest->x = (nx & 0x8000u) ? 0 : (int16_t)nx;
    pest->y = (ny & 0x8000u) ? 0 : (int16_t)ny;

    /* Native DEC is unconditional, even for an entry value of zero. */
    motion->phaseTicks = (uint16_t)(motion->phaseTicks - 1u);

    if (motion->phaseTicks == 0u)
    {
        pest->action1 = 0;
        return true;
    }

    return false;
}

uint16_t Rastan_PestShape(
    const RastanDcbView *pest,
    uint16_t variantSelector)
{
    /*
     * $C54B uses `(STEP1 & $FFFE) + variantSelector` as a byte offset into
     * the 16-word table, then STEP1 advances and wraps at 8.
     */
    uint16_t phase = pest->step1 & 7u;
    uint16_t frame = (phase >> 1) & 3u;
    uint16_t base = (variantSelector >> 1);

    if (base >= 12u)
        base = 12u;

    return (uint16_t)(kPestShapes[base + frame] | pest->face);
}

RastanPestHitOutcome Rastan_PestClassifyHit(
    uint16_t collisionReturn)
{
    return ((collisionReturn & 0x00FFu) != 0u)
        ? RAST_PEST_HIT_CONVERT_TO_IMPACT
        : RAST_PEST_HIT_NONE;
}
