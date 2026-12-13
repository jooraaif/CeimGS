/*
 CeimGS - Dragon runtime

 Bind Dragon behavior to resident object state and game services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dragon_runtime.h"
#include "../enemies/rastan_resident_range.h"

static const uint16_t kDragonHandlers[6] = {
    0xEC87, 0xED24, 0xED55, 0xED5D, 0xED85, 0xEE0B
};

/* Byte table at $ED1A, read with X as a byte offset then masked to low byte. */
static const uint8_t kTrackSelectors[10] = {
    0x02,0x02,0x04,0x04,0x06,0x06,0x08,0x08,0x0A,0x0A
};

RastanDcbIndex Rastan_DragonConstruct(
    RastanDragonPrivate *dragon,
    int16_t spawnX,
    int16_t incomingY)
{
    /*
     * $EC3C:
     *   EC00 = X
     *   EC02 = incomingY - 16
     *   allocate type $7A with original X/Y registers (Y is NOT EC02)
     *   DCB shapeSet = 2
     *   EC38 = 100
     *   EC08/EC06/EC1E/EC1C = 0
     *   EC04 = 30
     */
    RastanDcbIndex dcb;
    RastanDcbView v;

    dragon->x = spawnX;
    dragon->y = (int16_t)(incomingY - 16);

    /* $EC3F TYA / SBC #$10 / STA EC02 changes A, not Y.
     * $EC49 JSR $3807 stores incoming Y in the master DCB. $34E1
     * later uses this stationary anchor, not the private moving pose. */
    dcb = Rastan_DcbAlloc(RAST_DCB_DRAGON_MASTER, spawnX, incomingY);
    v = Rastan_DcbRead(dcb);
    v.shapeSet = 2;
    Rastan_DcbWrite(dcb, &v);

    dragon->masterDcb = dcb;
    dragon->health = RAST_DRAGON_INITIAL_HEALTH;
    dragon->action1 = RAST_DRAGON_TRACK_IDLE;
    dragon->face = 0;
    dragon->raw1E = 0;
    dragon->animStep = 0;
    dragon->raw04 = 30;

    return dcb;
}

uint16_t Rastan_DragonHandlerAddress(uint16_t action1)
{
    if ((action1 & 1u) != 0u || action1 > RAST_DRAGON_DEATH)
        return 0;
    return kDragonHandlers[action1 >> 1];
}

uint16_t Rastan_DragonChooseAimSelector(
    int16_t facingNormalizedDx,
    int16_t vertical)
{
    const uint16_t dx = (uint16_t)facingNormalizedDx;
    uint16_t v = (uint16_t)vertical;

    /* $EF47-$EF87: branch on signed vertical word, but compare the
     * horizontal word using unsigned CMP/BCC. Every ASL wraps at 16 bits.
     * Negative facing-normalized DX is deliberately NOT absolute-valued. */
    if ((v & 0x8000u) == 0u)
    {
        if (dx < (uint16_t)(v << 1))
            return 0x0008u;
        if (dx < (uint16_t)(v << 3))
            return 0x0004u;
        return 0x0000u;
    }

    v = (uint16_t)(0u - v);
    if (dx < v)
        return 0x0010u;
    if (dx < (uint16_t)(v << 3))
        return 0x000Cu;
    return 0x0000u;
}

uint16_t Rastan_DragonAimFromPlayer(
    const RastanDragonPrivate *dragon,
    int16_t playerX, int16_t playerY)
{
    uint16_t dx = (uint16_t)((uint16_t)dragon->x - (uint16_t)playerX);
    const uint16_t y = (uint16_t)dragon->y;
    /* $EF3E SEC / SBC #44 / SBC playerY: the second subtraction
     * consumes the first subtraction's borrow, even across word wrap. */
    const uint16_t vertical = (uint16_t)(y - 68u - (uint16_t)playerY -
        (y < 68u ? 1u : 0u));
    if ((dragon->face & 0x8000u) != 0u)
        dx = (uint16_t)(0u - dx);
    return Rastan_DragonChooseAimSelector((int16_t)dx, (int16_t)vertical);
}

uint16_t Rastan_DragonTrajectoryFamily(
    uint16_t aimSelector,
    uint16_t previousAction1)
{
    /*
     * $F7F4:
     * family = selector >> 1;
     * selector $10 normally maps to family 10, but previous Action1 $08
     * retains family 8.
     */
    uint16_t family = aimSelector >> 1;

    if (family == 8u && previousAction1 != RAST_DRAGON_RETURN_IDLE)
        family = 10u;

    return family;
}


RastanDragonHorizontalUpdate Rastan_DragonTrackHorizontal(
    RastanDragonPrivate *dragon,
    int16_t playerX)
{
    int16_t dir;
    uint16_t distance;
    int16_t nextX;

    if ((uint16_t)playerX >= (uint16_t)dragon->x)
    {
        dragon->face = 0x8000u;
        dir = 1;
    }
    else
    {
        dragon->face = 0x0000u;
        dir = -1;
    }

    distance = Rastan_ModularAttackDistance(dragon->x, playerX);

    if (distance < 60u)
    {
        nextX = (int16_t)(dragon->x - dir);
        if ((uint16_t)nextX >= 0x0030u && (uint16_t)nextX < 0x00F0u)
            dragon->x = nextX;
        return RAST_DRAGON_HORIZONTAL_AWAY;
    }

    if (distance < 65u)
        return RAST_DRAGON_HORIZONTAL_HOLD;

    nextX = (int16_t)(dragon->x + dir);
    if ((uint16_t)nextX >= 0x0030u && (uint16_t)nextX < 0x00F0u)
        dragon->x = nextX;
    return RAST_DRAGON_HORIZONTAL_TOWARD;
}

uint16_t Rastan_DragonAdvanceTrackAnimation(
    RastanDragonPrivate *dragon)
{
    uint16_t index = dragon->animStep;
    uint16_t selector;

    if (index > 9u)
        index = 9u;

    /* $ECCA: away branch writes the byte-table selector to raw $EC0A. */
    selector = kTrackSelectors[index];
    dragon->raw0A = selector;

    if (index == 0u)
        dragon->animStep = 9u;
    else
        dragon->animStep = (uint16_t)(index - 1u);

    return selector;
}

uint16_t Rastan_DragonAdvanceTrackAnimationToward(
    RastanDragonPrivate *dragon)
{
    uint16_t index = dragon->animStep;
    uint16_t selector;

    if (index > 9u)
        index = 0u;

    /* $ECF6: toward branch uses the same table, then increments/wraps. */
    selector = kTrackSelectors[index];
    dragon->raw0A = selector;
    ++index;
    dragon->animStep = (index < 10u) ? index : 0u;
    return selector;
}

RastanDragonStartFire Rastan_DragonEnterStartFire(
    RastanDragonPrivate *dragon)
{
    RastanDragonStartFire s;

    /*
     * `$ED24`: snapshot master X/Y into EC2A/EC2C, allocate type $7C,
     * clear EC30, then set master Action1 $04.
     */
    dragon->fireOriginX = dragon->x;
    dragon->fireOriginY = dragon->y;
    dragon->fireGrowth = 0;
    dragon->action1 = RAST_DRAGON_FIRE_ACTIVE;

    s.spawnX = dragon->fireOriginX;
    s.spawnY = dragon->fireOriginY;
    s.dcbType = RAST_DCB_DRAGON_FIRE;
    return s;
}

void Rastan_DragonEnterFireActive(
    RastanDragonPrivate *dragon)
{
    /*
     * `$ED55`: TSB #$0002 against EC10. This is a bitwise OR, not an
     * assignment of an arbitrary "frame 2".
     */
    dragon->renderSelector |= 0x0002u;
}

bool Rastan_DragonAdvanceFireHold(
    RastanDragonPrivate *dragon,
    int16_t playerX)
{
    dragon->face = ((uint16_t)playerX >= (uint16_t)dragon->x) ? 0x8000u : 0x0000u;

    /* $ED6E is an unconditional 16-bit DEC; zero wraps to $FFFF. */
    dragon->holdTimer = (uint16_t)(dragon->holdTimer - 1u);
    if (dragon->holdTimer == 0u)
    {
        dragon->action1 = RAST_DRAGON_RETURN_IDLE;
        return true;
    }

    return false;
}

bool Rastan_DragonAdvanceReturnIdle(
    RastanDragonPrivate *dragon,
    int16_t playerX,
    int16_t playerY)
{
    uint16_t savedSelector;
    uint16_t aim;
    int16_t dir;
    uint16_t distance;
    int16_t dy;

    /*
     * $ED85 differs subtly from TRACK/IDLE.  It computes the same 60/65
     * deadband direction, but the authored bound compares at $EDBE..$EDC6
     * converge on an unconditional $EDCB store.  Therefore non-hold frames
     * always commit the candidate X; do not import TRACK's $30..$EF clamp.
     */
    if ((uint16_t)playerX >= (uint16_t)dragon->x)
    {
        dragon->face = 0x8000u;
        dir = 1;
    }
    else
    {
        dragon->face = 0x0000u;
        dir = -1;
    }
    distance = Rastan_ModularAttackDistance(dragon->x, playerX);
    if (distance < 60u)
        dir = (int16_t)-dir;
    if (distance < 60u || distance >= 65u)
        dragon->x = (int16_t)(dragon->x + dir);

    dragon->raw0A = 0;

    /* $EDD1..$EDD9 preserves EC10 while using $EF29 only as classifier. */
    savedSelector = dragon->renderSelector;
    aim = Rastan_DragonAimFromPlayer(dragon, playerX, playerY);
    dragon->renderSelector = savedSelector;

    /* $EDDD BEQ $EDFF bypasses the vertical update AND cutoff. */
    if (aim != 0u)
    {
        dy = (aim < 0x000Cu) ? -2 : 2;
        dragon->y = (int16_t)(dragon->y + dy);
        if ((uint16_t)dragon->y >= 0x01B0u)
        {
            dragon->y = 0x01B0;
            dragon->action1 = RAST_DRAGON_TRACK_IDLE;
            return true;
        }
    }

    return false;
}

void Rastan_DragonAdvanceDeathState(
    RastanDragonPrivate *dragon)
{
    /*
     * `$EE0B`: LSR EC20; if EC26 is nonnegative, LSR EC26.
     * These raw decay words remain raw because their presentation role is
     * proven only operationally.
     */
    dragon->raw20 = (int16_t)((uint16_t)dragon->raw20 >> 1);
    if (dragon->raw26 >= 0)
        dragon->raw26 = (int16_t)((uint16_t)dragon->raw26 >> 1);
}

RastanDragonBreathResult Rastan_DragonTickBreathHelper(
    RastanDragonPrivate *dragon,
    int16_t playerX,
    int16_t playerY,
    uint16_t rngWord)
{
    uint16_t selector;

    /*
     * $F7C3 begins every master update:
     *   DEC EC28
     *   BPL return
     */
    dragon->breathCooldown = (int16_t)(dragon->breathCooldown - 1);
    if (dragon->breathCooldown >= 0)
        return RAST_DRAGON_BREATH_NONE;

    if (dragon->action1 == RAST_DRAGON_DEATH)
        return RAST_DRAGON_BREATH_BLOCKED_DEATH;

    if (Rastan_ModularAttackDistance(dragon->x, playerX) >= 0x0050u)
    {
        /*
         * Out-of-range path stores zero, causing another expiry on the next
         * master update rather than loading a long cooldown.
         */
        dragon->breathCooldown = 0;
        return RAST_DRAGON_BREATH_BLOCKED_RANGE;
    }

    dragon->previousAction1 = dragon->action1;
    dragon->action1 = RAST_DRAGON_START_FIRE;

    /*
     * $EF29 receives horizontal distance normalized by EC06 facing.
     * Vertical input is dragonY - 68 - playerY.
     */
    selector = Rastan_DragonAimFromPlayer(dragon, playerX, playerY);

    dragon->renderSelector = selector;
    dragon->trajectoryFamily =
        Rastan_DragonTrajectoryFamily(selector, dragon->previousAction1);

    dragon->fireFace = dragon->face;
    dragon->fireGrowth = 0;

    /* successful trigger reload: (RNG & $0F) + 20 = 20..35 */
    dragon->breathCooldown = (int16_t)((rngWord & 0x000Fu) + 20u);

    return RAST_DRAGON_BREATH_STARTED;
}

RastanDragonHitResult Rastan_DragonApplyIncomingPrimaryHit(
    RastanDragonPrivate *dragon,
    uint16_t collisionReturn)
{
    uint16_t damage = (uint16_t)(collisionReturn & 0x00FFu);
    uint16_t before = dragon->health;
    if (damage == 0u)
        return RAST_DRAGON_HIT_NONE;
    dragon->health = (uint16_t)(before - damage);
    return (damage >= before) ? RAST_DRAGON_HIT_KILLED : RAST_DRAGON_HIT_SURVIVED;
}

RastanDragonHitResult Rastan_DragonApplyIncomingHit(
    RastanDragonPrivate *dragon,
    uint16_t collisionReturn)
{
    uint16_t damage;

    /*
     * $F043:
     *   AND #$00FF
     *   ASL
     *   zero -> ordinary cleanup/return
     *
     * Thus accepted incoming player damage is doubled before being removed
     * from the private EC38 100-point pool.
     */
    damage = (uint16_t)((collisionReturn & 0x00FFu) << 1);

    if (damage == 0u)
        return RAST_DRAGON_HIT_NONE;

    if (damage >= dragon->health)
    {
        dragon->health = (uint16_t)(dragon->health - damage);
        return RAST_DRAGON_HIT_KILLED;
    }

    dragon->health = (uint16_t)(dragon->health - damage);
    return RAST_DRAGON_HIT_SURVIVED;
}

RastanDragonDeathSpawn Rastan_DragonBeginDeath(
    RastanDragonPrivate *dragon)
{
    RastanDragonDeathSpawn d;

    /*
     * $F06B+:
     *   score 0x012C
     *   EC08 = $0A
     *   EC34 = $0A
     *   allocate $7E at EC00-14, EC02+15
     *   DCB $2D19 = 40
     *   DCB $2D91 = 30
     */
    dragon->action1 = RAST_DRAGON_DEATH;
    dragon->previousAction1 = RAST_DRAGON_DEATH;

    d.x = (int16_t)(dragon->x - 14);
    d.y = (int16_t)(dragon->y + 15);
    d.timer2D19 = 40;
    d.timer2D91 = 30;
    return d;
}

uint16_t Rastan_DragonKillScoreUnits(void)
{
    return 0x012Cu;
}
