/*
 CeimGS - Serpent runtime

 Original movement, bite and animation state updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_snake_runtime.h"
#include "rastan_resident_range.h"

static const uint16_t kSnakeHandlers[9] = {
    0xEC56, 0xEC62, 0xECF8, 0xED51, 0xED9C,
    0xEDE6, 0xEE29, 0xEE7A, 0xEF20
};

/* $ECEC contains eight words, but $ECCF wraps when the OLD STEP1 is 5. */
static const uint16_t kSnakeTravelShapes[8] = {
    0x0D00, 0x0D00, 0x0D01, 0x0D01,
    0x0D02, 0x0D02, 0x0D01, 0x0D01
};

static const uint16_t kSnakeAttackShapes[8] = {
    0x0D03, 0x0D03, 0x0D04, 0x0D04,
    0x0D04, 0x0D04, 0x0D03, 0x0D03
};

static const int16_t kRiseY[4]   = { -4, -3, -2, -1 };
static const int16_t kFallY[4]   = {  1,  2,  3,  4 };
static const int16_t kStepUpY[5] = { -6, -6, -6, -6, -8 };
static const int16_t kSettleY[4] = { -4, -2, -1, -1 };

/* $EFA7 and $EFB3: raw six-word collision records selected by FACE sign. */
static const RastanSnakeRawAttackRecord kAttackRecords[2] = {
    {{ -16, 3, -20, -10, -16, -25 }},
    {{  -3,16, -20, -10,  16, -25 }}
};

static void sync_face_from_vx(RastanDcbView *snake)
{
    snake->face = ((int16_t)snake->xtra1 < 0) ? 0x0000u : 0x8000u;
}

RastanDcbIndex Rastan_SnakeConstruct(
    int16_t spawnX, int16_t spawnY, int16_t playerX)
{
    RastanDcbIndex dcb = Rastan_DcbAlloc(RAST_SNAKE_TYPE, spawnX, spawnY);
    RastanDcbView v = Rastan_DcbRead(dcb);

    v.shapeSet = 2;
    v.life = RAST_SNAKE_RAW_CLASS_FIELD; /* $2BB1, proven not HP */
    v.timer = 0; /* Constructor executes STZ $2F71. */
    v.action1 = RAST_SNAKE_GROUND_MOVE;
    v.step1 = 0;
    v.action2 = 0;
    v.step2 = 0;

    if ((uint16_t)playerX >= (uint16_t)v.x)
    {
        v.xtra1 = 0x0002u;
        v.face = 0x8000u;
    }
    else
    {
        v.xtra1 = 0xFFFEu;
        v.face = 0x0000u;
    }

    Rastan_DcbWrite(dcb, &v);
    return dcb;
}

uint16_t Rastan_SnakeHandlerAddress(uint16_t action1)
{
    if ((action1 & 1u) != 0u || action1 > RAST_SNAKE_ATTACK_CONTINUE)
        return 0;
    return kSnakeHandlers[action1 >> 1];
}

RastanSnakeProbeWork Rastan_SnakeBuildProbeWork(
    const RastanDcbView *snake)
{
    RastanSnakeProbeWork w;
    const int16_t vx = (int16_t)snake->xtra1;

    /* Exact $EFBF helper. */
    w.anchorX = (int16_t)(snake->x + ((vx < 0) ? -8 : 8));
    w.anchorY = snake->y;
    w.face = snake->face;
    w.raw50 = -15;
    w.raw52 = 0;
    w.raw54 = -2;
    w.raw56 = 3;
    return w;
}

bool Rastan_SnakeAdvanceMotionChecked(
    RastanDcbView *snake,
    const RastanSnakeMotionInputs *inputs,
    RastanSnakeAirborneBodyFn beforeAirborne,
    void *user)
{
    for (;;)
    {
        uint16_t i;

        switch (snake->action1)
        {
        case RAST_SNAKE_COMBAT_DRAW:
        case RAST_SNAKE_ATTACK_CONTINUE:
            return true;

        case RAST_SNAKE_GROUND_MOVE:
            /*
             * $EC62 decodes raw A from $A2C9 by repeated DEC A:
             *   0 -> reverse
             *   1 -> advance X
             *   2 -> Action1 $0C, STEP2=returned Y
             *   3 -> Action1 $08
             *   other -> Action1 $04
             */
            if (inputs->groundProbeA == 0u)
            {
                snake->xtra1 = (uint16_t)(-(int16_t)snake->xtra1);
                sync_face_from_vx(snake);
                return true;
            }
            if (inputs->groundProbeA == 1u)
            {
                snake->x = (int16_t)(snake->x + (int16_t)snake->xtra1);
                return true;
            }
            if (inputs->groundProbeA == 2u)
            {
                snake->action1 = RAST_SNAKE_STEP_UP;
                snake->step1 = 0;
                snake->step2 = inputs->groundProbeY;
                continue; /* shipping JMP $EE29 */
            }
            if (inputs->groundProbeA == 3u)
            {
                snake->action1 = RAST_SNAKE_LEDGE_FALL_START;
                snake->step1 = 0;
                continue; /* shipping JMP $ED9C */
            }
            snake->action1 = RAST_SNAKE_LEAP_RISE;
            snake->step1 = 0;
            continue; /* shipping JMP $ECF8 */

        case RAST_SNAKE_LEAP_RISE:
            i = snake->step1;
            if (i >= 4u)
            {
                snake->action1 = RAST_SNAKE_LEAP_FALL;
                snake->step1 = 0;
                continue; /* $ED0B JMP $ED51 */
            }
            if (beforeAirborne != 0 && !beforeAirborne(snake, user))
                return false; /* retail $EFEF aborts before motion */
            snake->step1 = (uint16_t)(i + 1u);
            snake->y = (int16_t)(snake->y + kRiseY[i]);
            snake->x = (int16_t)(snake->x + 2 * (int16_t)snake->xtra1);
            sync_face_from_vx(snake);
            return true;

        case RAST_SNAKE_LEAP_FALL:
            i = snake->step1;
            if (i >= 4u)
            {
                snake->action1 = RAST_SNAKE_GROUND_MOVE;
                snake->step1 = 0;
                continue; /* $ED64 JMP $EC62 */
            }
            if (beforeAirborne != 0 && !beforeAirborne(snake, user))
                return false; /* retail $EFEF aborts before motion */
            snake->step1 = (uint16_t)(i + 1u);
            snake->y = (int16_t)(snake->y + kFallY[i]);
            snake->x = (int16_t)(snake->x + 2 * (int16_t)snake->xtra1);
            return true;

        case RAST_SNAKE_LEDGE_FALL_START:
            i = snake->step1;
            if (i >= 4u)
            {
                snake->action1 = RAST_SNAKE_LEDGE_FALL;
                snake->step1 = 0;
                continue; /* $EDAF JMP $EDE6 */
            }
            if (beforeAirborne != 0 && !beforeAirborne(snake, user))
                return false; /* retail $EFEF aborts before motion */
            snake->step1 = (uint16_t)(i + 1u);
            snake->y = (int16_t)(snake->y + kFallY[i]);
            snake->x = (int16_t)(snake->x + (int16_t)snake->xtra1);
            return true;

        case RAST_SNAKE_LEDGE_FALL:
            if (!inputs->ledgeGroundCarrySet)
            {
                if (beforeAirborne != 0 && !beforeAirborne(snake, user))
                    return false;
                snake->y = (int16_t)(snake->y + 6);
                return true;
            }

            snake->action1 = RAST_SNAKE_GROUND_MOVE;
            snake->step1 = 0;
            /*
             * $EDF9..$EE09 deliberately does CLC / SBC #0 after alignment.
             * CLC makes SBC subtract one: aligned ground Y - 1.
             */
            snake->y = (int16_t)((((uint16_t)(snake->y + inputs->rawDp0E + 4)) & 0xFFE0u) - 1u);
            continue; /* shipping JMP $EC62 */

        case RAST_SNAKE_STEP_UP:
            i = snake->step1;
            snake->step1 = (uint16_t)(i + 1u);

            if (i == 4u)
            {
                snake->step1 = 0;
                snake->step2 = (uint16_t)(snake->step2 - 1u);
                if (snake->step2 == 0u)
                {
                    snake->action1 = RAST_SNAKE_STEP_SETTLE;
                    snake->step1 = 0;
                    continue; /* shipping JMP $EE7A */
                }
                i = 4u;
            }

            if (i < 5u)
                snake->y = (int16_t)(snake->y + kStepUpY[i]);
            sync_face_from_vx(snake);
            return true;

        case RAST_SNAKE_STEP_SETTLE:
            i = snake->step1;
            snake->step1 = (uint16_t)(i + 1u);

            if (i == 4u)
            {
                snake->action1 = RAST_SNAKE_GROUND_MOVE;
                snake->step1 = 0;
                continue; /* shipping JMP $EC62 */
            }

            if (i < 4u)
            {
                snake->x = (int16_t)(snake->x + (int16_t)snake->xtra1);
                snake->y = (int16_t)(snake->y + kSettleY[i]);
            }
            return true;

        default:
            return true;
        }
    }
}

void Rastan_SnakeAdvanceMotion(
    RastanDcbView *snake,
    const RastanSnakeMotionInputs *inputs)
{
    (void)Rastan_SnakeAdvanceMotionChecked(snake, inputs, 0, 0);
}

uint16_t Rastan_SnakeAdvanceTravelFrame(RastanDcbView *snake)
{
    uint16_t i = snake->step1;

    snake->step1 = (uint16_t)(i + 1u);
    if (i == 5u)
        snake->step1 = 0;

    /* Only entries 0..5 are reachable from shipping $ECCF. */
    return kSnakeTravelShapes[(i <= 5u) ? i : 0u];
}

bool Rastan_SnakeTryBeginAttack(
    RastanDcbView *snake, int16_t playerX, int16_t playerY)
{
    if (snake->action2 != 0u)
        return false;

    /* $EF47: strict |dx| < 20 and |dy| < 50. */
    if (Rastan_ModularAttackDistance(playerX, snake->x) >= 20u ||
        Rastan_ModularAttackDistance(playerY, snake->y) >= 50u)
        return false;

    Rastan_SnakeBeginAttack(snake);
    return true;
}

void Rastan_SnakeBeginAttack(RastanDcbView *snake)
{
    snake->action2 = (uint16_t)(snake->action2 + 1u); /* shipping INC */
    snake->step2 = 0;
    snake->action1 = RAST_SNAKE_COMBAT_DRAW;
}

RastanSnakeAttackStep Rastan_SnakeAdvanceAttack(
    RastanDcbView *snake)
{
    RastanSnakeAttackStep out;
    uint16_t i;

    out.shape = 0x0D00u;
    out.attackActive = false;
    out.collisionWindow = false;
    out.collisionRecord = 0;

    if (snake->action2 == 0u)
        return out;

    out.attackActive = true;
    i = snake->step2;

    /* $EECB: completion test occurs before frame 8 is processed. */
    if (i == 8u)
    {
        snake->step2 = 0;
        snake->action2 = 0;
        snake->action1 = RAST_SNAKE_GROUND_MOVE;
        out.attackActive = false;
        return out;
    }

    if (i >= 3u && i < 7u)
    {
        const uint16_t right = ((snake->face & 0x8000u) != 0u) ? 1u : 0u;
        out.collisionWindow = true;
        out.collisionRecord = &kAttackRecords[right];
    }

    if (i < 8u)
    {
        snake->step2 = (uint16_t)(i + 1u);
        out.shape = kSnakeAttackShapes[i];
    }

    return out;
}

RastanSnakeHitOutcome Rastan_SnakeClassifyBodyHit(
    const RastanDcbView *snake,
    int16_t playerX, int16_t playerY,
    uint16_t collisionReturn)
{
    /* $EFEF: body collision is skipped outside the 256 x 320 window. */
    if (Rastan_UnsignedCoordinateDistance(playerX, snake->x) >= 0x0100u ||
        Rastan_UnsignedCoordinateDistance(playerY, snake->y) >= 0x0140u)
        return RAST_SNAKE_HIT_OFFSCREEN_CLEANUP;

    return ((collisionReturn & 0x00FFu) != 0u)
        ? RAST_SNAKE_HIT_KILLED_REWARD_3
        : RAST_SNAKE_HIT_NONE;
}

RastanSnakeHitOutcome Rastan_SnakeClassifyAttackHit(
    uint16_t collisionReturn)
{
    return ((collisionReturn & 0x00FFu) != 0u)
        ? RAST_SNAKE_HIT_KILLED_REWARD_2
        : RAST_SNAKE_HIT_NONE;
}
