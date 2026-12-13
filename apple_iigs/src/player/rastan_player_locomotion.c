/*
 CeimGS - Player locomotion

 Reconstruct native movement and locomotion state updates.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_locomotion.h"

/* Authored per-update displacement curves, not a velocity/gravity
 * integrator. Their step counts and the terrain filters together define
 * the original jump height, duration and response to ceilings. */
static const int16_t kJumpUp[6] = {-11,-9,-7,-5,-3,-1};
static const int16_t kJumpDown[6] = {1,3,5,7,9,11};
static const int16_t kHighJumpUp[8] = {-15,-13,-12,-10,-8,-6,-3,-1};
static const int16_t kHighJumpDown[8] = {1,3,6,8,10,12,13,15};

static RastanTerrainProbeSetup PlayerSetup(uint16_t x, uint16_t y)
{
    RastanTerrainProbeSetup s;
    s.anchorX = (int16_t)x;
    s.anchorY = (int16_t)y;
    s.raw50 = -14;
    s.raw52 = 25;
    s.raw54 = -4;
    s.raw56 = 3;
    return s;
}

static int16_t FilterHorizontal(
    const RastanTerrainProbeSetup *setup,
    int16_t requested,
    const RastanTerrainMemory *memory)
{
    if (requested < 0)
        return (int16_t)Rastan_TerrainPrimitive3750WithX(
            setup, 0, requested, memory);
    return (int16_t)Rastan_TerrainPrimitive36F9WithX(
        setup, 0, requested, memory);
}

static bool HasHorizontalInput(uint16_t inputWord)
{
    return (inputWord & (RASTAN_INPUT_LEFT | RASTAN_INPUT_RIGHT)) != 0u;
}

/* Recreate sign-preserving CMP/ROR without depending on the C compiler's
 * treatment of right shift on a negative signed integer. */
static int16_t SignedHalfViaCmpRor(int16_t value)
{
    const uint16_t u = (uint16_t)value;
    const uint16_t carryIn = (u >= 0x8000u) ? 0x8000u : 0u;
    return (int16_t)((u >> 1) | carryIn);
}

RastanPlayerWalkKernelResult Rastan_PlayerWalkKernel(
    const RastanPlayerWalkKernelInput *input,
    const RastanTerrainMemory *memory)
{
    RastanPlayerWalkKernelResult r;
    RastanTerrainProbeSetup setup;
    int16_t speed;
    bool walkingRule;

    r.action1 = input ? input->action1 : RASTAN_PLAYER_STAND;
    r.step1 = input ? input->step1 : 0u;
    r.requestedDeltaX = 0;
    r.appliedDeltaX = 0;
    r.posX = input ? input->posX : 0u;
    r.stoppedToStand = false;
    r.reenteredWalk = false;

    if (!input)
        return r;
    if (input->action1 != RASTAN_PLAYER_START_WALK &&
        input->action1 != RASTAN_PLAYER_WALK)
        return r;

    if (!HasHorizontalInput(input->inputWord) || (int16_t)input->faceChangeWord < 0)
    {
        r.action1 = RASTAN_PLAYER_STAND;
        r.step1 = 0u;
        r.stoppedToStand = true;
        return r;
    }

    walkingRule = (input->action1 == RASTAN_PLAYER_WALK);
    if (input->action1 == RASTAN_PLAYER_START_WALK && input->step1 >= 14u)
    {
        r.action1 = RASTAN_PLAYER_WALK;
        r.step1 = 0u;
        r.reenteredWalk = true;
        walkingRule = true;
    }
    else if (input->action1 == RASTAN_PLAYER_WALK && input->step1 >= 14u)
    {
        r.step1 = 0u;
    }

    speed = RASTAN_PLAYER_WALK_SPEED_FAST;
    if (walkingRule)
    {
        if ((int16_t)input->raw30D9 < 0)
            speed = RASTAN_PLAYER_WALK_SPEED_SLOW;
    }
    else
    {
        if ((int16_t)input->raw30D9 < 0 || input->step1 < 2u)
            speed = RASTAN_PLAYER_WALK_SPEED_SLOW;
    }

    /* BIT $9D2F / BVC: bit 14 (LEFT) wins the sign decision. */
    if ((input->inputWord & RASTAN_INPUT_LEFT) != 0u)
        speed = (int16_t)-speed;

    r.requestedDeltaX = speed;
    setup = PlayerSetup(input->posX, input->posY);
    r.appliedDeltaX = FilterHorizontal(&setup, speed, memory);
    r.posX = (uint16_t)(input->posX + (uint16_t)r.appliedDeltaX);
    return r;
}

RastanPlayerJumpLaunchResult Rastan_PlayerJumpLaunch8F4F(
    uint16_t inputWord,
    bool raw9CD2NonZero,
    uint16_t raw9D2E)
{
    RastanPlayerJumpLaunchResult r;
    int16_t momentum = 0;

    if (HasHorizontalInput(inputWord))
    {
        /* BIT uses N from the input memory word: RIGHT (bit15) wins. */
        momentum = (inputWord & RASTAN_INPUT_RIGHT) ? 4 : -4;
    }

    if (raw9CD2NonZero)
    {
        r.action1 = RASTAN_PLAYER_RAW_1E;
        r.horizontalMomentum = SignedHalfViaCmpRor(momentum);
        return r;
    }

    if ((raw9D2E & 0x4000u) != 0u)
    {
        r.action1 = RASTAN_PLAYER_HIGH_JUMP_UP;
        r.horizontalMomentum = SignedHalfViaCmpRor(momentum);
        return r;
    }

    r.action1 = RASTAN_PLAYER_JUMP_UP;
    r.horizontalMomentum = momentum;
    return r;
}

static int16_t LowJumpHorizontalRequest(int16_t momentum, uint16_t oldStep)
{
    const bool outerPhase = (oldStep < 2u || oldStep >= 4u);
    if (outerPhase && momentum >= 4)
        return 2;
    if (outerPhase && momentum <= -4)
        return -2;
    return momentum;
}

static RastanPlayerJumpKernelResult JumpKernelInternal(
    const RastanPlayerJumpKernelInput *input,
    const RastanTerrainMemory *memory,
    bool crossedApex)
{
    RastanPlayerJumpKernelResult r;
    RastanTerrainProbeSetup setup;
    uint16_t oldStep;
    uint16_t limit;
    const int16_t *table;
    bool rising;
    bool lowJump;

    r.action1 = input->action1;
    r.step1 = input->step1;
    r.posX = input->posX;
    r.posY = input->posY;
    r.requestedDeltaY = 0;
    r.appliedDeltaY = 0;
    r.requestedDeltaX = 0;
    r.appliedDeltaX = 0;
    r.horizontalMomentum = input->horizontalMomentum;
    r.delegatedToFall = false;
    r.crossedApexThisUpdate = crossedApex;

    rising = (input->action1 == RASTAN_PLAYER_JUMP_UP ||
              input->action1 == RASTAN_PLAYER_HIGH_JUMP_UP);
    lowJump = (input->action1 == RASTAN_PLAYER_JUMP_UP ||
               input->action1 == RASTAN_PLAYER_JUMP_DOWN);

    if (input->action1 == RASTAN_PLAYER_JUMP_UP)
    {
        limit = 6u;
        table = kJumpUp;
    }
    else if (input->action1 == RASTAN_PLAYER_JUMP_DOWN)
    {
        limit = 6u;
        table = kJumpDown;
    }
    else if (input->action1 == RASTAN_PLAYER_HIGH_JUMP_UP)
    {
        limit = 8u;
        table = kHighJumpUp;
    }
    else if (input->action1 == RASTAN_PLAYER_HIGH_JUMP_DN)
    {
        limit = 8u;
        table = kHighJumpDown;
    }
    else
    {
        return r;
    }

    oldStep = input->step1;
    /* The upward handler tail-enters descent at the apex. Consume the
     * first downward displacement now, not after an extra stationary
     * simulation update at the top of the jump. */
    if (oldStep >= limit)
    {
        if (rising)
        {
            RastanPlayerJumpKernelInput down = *input;
            down.action1 = lowJump ? RASTAN_PLAYER_JUMP_DOWN
                                   : RASTAN_PLAYER_HIGH_JUMP_DN;
            down.step1 = 0u;
            r = JumpKernelInternal(&down, memory, true);
            r.crossedApexThisUpdate = true;
            return r;
        }

        r.action1 = RASTAN_PLAYER_FALL;
        r.step1 = 0u;
        r.delegatedToFall = true;
        return r;
    }

    r.step1 = (uint16_t)(oldStep + 1u);
    setup = PlayerSetup(input->posX, input->posY);
    r.requestedDeltaY = table[oldStep];
    if (rising)
        r.appliedDeltaY = Rastan_TerrainProbe37B1(
            &setup, r.requestedDeltaY, memory);
    else
        r.appliedDeltaY = r.requestedDeltaY;
    r.posY = (uint16_t)(input->posY + (uint16_t)r.appliedDeltaY);

    if (lowJump)
        r.requestedDeltaX = LowJumpHorizontalRequest(input->horizontalMomentum, oldStep);
    else
        r.requestedDeltaX = input->horizontalMomentum;

    /* $9AB4 snapshots Y into DP $4C at handler entry. The side probes read
     * that saved origin, even after the visible $2EF9 Y has been updated. */
    r.appliedDeltaX = FilterHorizontal(&setup, r.requestedDeltaX, memory);
    r.posX = (uint16_t)(input->posX + (uint16_t)r.appliedDeltaX);

    /* Retail DOWN handlers clear $3151 when terrain changed the requested X. */
    if (!rising && r.appliedDeltaX != r.requestedDeltaX)
        r.horizontalMomentum = 0;

    return r;
}

RastanPlayerJumpKernelResult Rastan_PlayerJumpKernel(
    const RastanPlayerJumpKernelInput *input,
    const RastanTerrainMemory *memory)
{
    RastanPlayerJumpKernelResult zero;
    zero.action1 = input ? input->action1 : 0u;
    zero.step1 = input ? input->step1 : 0u;
    zero.posX = input ? input->posX : 0u;
    zero.posY = input ? input->posY : 0u;
    zero.requestedDeltaY = 0;
    zero.appliedDeltaY = 0;
    zero.requestedDeltaX = 0;
    zero.appliedDeltaX = 0;
    zero.horizontalMomentum = input ? input->horizontalMomentum : 0;
    zero.delegatedToFall = false;
    zero.crossedApexThisUpdate = false;
    if (!input)
        return zero;
    return JumpKernelInternal(input, memory, false);
}

