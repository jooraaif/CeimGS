/*
 CeimGS - Serpent terrain interaction

 Native support, terrain probes and movement constraints.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_snake_terrain_runtime.h"

RastanTerrainProbeSetup Rastan_SnakeTerrainProbeSetup(
    const RastanDcbView *snake)
{
    RastanTerrainProbeSetup setup = {0, 0, 0, 0, 0, 0};
    int16_t vx;

    if (snake == 0)
        return setup;

    vx = (int16_t)snake->xtra1;

    /*
     * Shipping DCBSKEL $EFBF:
     *
     *   anchorY = POSY
     *   anchorX = POSX + (XTRA1 < 0 ? -8 : +8)
     *   STZ $52
     *   $50 = -15
     *   $54 = -2
     *   $56 = +3
     */
    setup.anchorY = snake->y;
    setup.anchorX =
        (int16_t)(snake->x + ((vx < 0) ? -8 : +8));
    setup.raw50 = -15;
    setup.raw52 = 0;
    setup.raw54 = -2;
    setup.raw56 = +3;

    return setup;
}

uint16_t Rastan_SnakeTerrainSelector(const RastanDcbView *snake)
{
    return (snake != 0)
        ? (uint16_t)(snake->xtra1 ^ 0x8000u)
        : 0u;
}

RastanSnakeTerrainStep Rastan_SnakeAdvanceWithTerrain(
    RastanDcbView *snake,
    const RastanTerrainProbeOps *groundOps,
    const RastanTerrainMemory *memory)
{
    RastanSnakeMotionInputs input = {0, 0, false, 0};

    if (snake == 0 || snake->type != 0x40u)
        return RAST_SNAKE_TERRAIN_NOT_USED;

    switch (snake->action1)
    {
    case RAST_SNAKE_GROUND_MOVE: {
        RastanTerrainProbeSetup setup;
        RastanGroundClassResult g;

        if (groundOps == 0)
            return RAST_SNAKE_TERRAIN_NOT_USED;

        setup = Rastan_SnakeTerrainProbeSetup(snake);
        g = Rastan_ClassifyGroundA2C9(
            Rastan_SnakeTerrainSelector(snake),
            &setup,
            groundOps);

        input.groundProbeA = g.a;
        input.groundProbeY = g.y;

        Rastan_SnakeAdvanceMotion(snake, &input);
        return RAST_SNAKE_TERRAIN_GROUND_CLASSIFIED;
    }

    case RAST_SNAKE_LEDGE_FALL: {
        RastanTerrainProbeSetup setup;
        RastanTerrain368CResult landing;

        if (memory == 0)
            return RAST_SNAKE_TERRAIN_NOT_USED;

        setup = Rastan_SnakeTerrainProbeSetup(snake);
        landing = Rastan_TerrainPrimitive368C(
            &setup, 0, 0, memory);

        input.ledgeGroundCarrySet = landing.carrySet;

        /*
         * $368C begins:
         *   LDA $52
         *   STA $0E
         *
         * $EFBF executes STZ $52, so Snake rawDp0E is exactly zero.
         */
        input.rawDp0E = 0;

        Rastan_SnakeAdvanceMotion(snake, &input);
        return RAST_SNAKE_TERRAIN_LANDING_PROBED;
    }

    case RAST_SNAKE_LEAP_RISE:
    case RAST_SNAKE_LEAP_FALL:
    case RAST_SNAKE_LEDGE_FALL_START:
    case RAST_SNAKE_STEP_UP:
    case RAST_SNAKE_STEP_SETTLE:
        /*
         * These states use only controller-local tables/arithmetic until a
         * same-update tail transition potentially reaches a terrain state.
         *
         * The current controller API takes one input bundle for the whole
         * call. Zeroed terrain fields are safe only while these states do not
         * tail into $02/$0A during this invocation, so the adapter conservatively
         * advances one local controller call and leaves subsequent terrain
         * classification to the next scheduler entry.
         *
         * A future unified controller/router pass can inline the tail-loop with
         * terrain callbacks at each reached terrain state.
         */
        Rastan_SnakeAdvanceMotion(snake, &input);
        return RAST_SNAKE_TERRAIN_LOCAL_MOTION_ONLY;

    case RAST_SNAKE_COMBAT_DRAW:
    case RAST_SNAKE_ATTACK_CONTINUE:
    default:
        return RAST_SNAKE_TERRAIN_NOT_USED;
    }
}
