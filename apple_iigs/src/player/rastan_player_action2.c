/*
 CeimGS - Player secondary actions

 Reconstruct the player's native secondary action state and progression.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_action2.h"

#include <stddef.h>
#include <string.h>

static int IsDownwardBodyState(uint16_t action1)
{
    return action1 == 0x0008u || action1 == 0x000Cu || action1 == 0x0010u;
}

RastanPlayerAttackStart Rastan_PlayerSelectAttack(
    uint16_t buttonWord,
    uint16_t directionWord,
    uint16_t action1)
{
    RastanPlayerAttackStart out;
    memset(&out, 0, sizeof(out));

    if ((buttonWord & RAST_PLAYER_BUTTON_ATTACK) == 0u)
        return out;

    out.started = 1u;
    out.requestRawService0301B1 = 1u;
    out.serviceA = 0x6024u;
    out.serviceX = 0xC0C0u;
    out.serviceY = 0x8001u;
    out.state.step2 = 0u;

    if (action1 == 0x001Au || action1 == 0x001Cu)
    {
        out.state.action2 = RAST_PLAYER_ACTION2_ATTACK;
        return out;
    }

    if ((directionWord & (RAST_PLAYER_DIR_LEFT | RAST_PLAYER_DIR_RIGHT)) != 0u)
    {
        out.state.action2 = RAST_PLAYER_ACTION2_ATTACK;
        return out;
    }

    if ((directionWord & RAST_PLAYER_DIR_UP) != 0u)
    {
        out.state.action2 = RAST_PLAYER_ACTION2_ATTACK_UP;
        return out;
    }

    if ((directionWord & RAST_PLAYER_DIR_DOWN) != 0u && IsDownwardBodyState(action1))
    {
        out.state.action2 = RAST_PLAYER_ACTION2_ATTACK_DOWN;
        return out;
    }

    out.state.action2 = RAST_PLAYER_ACTION2_ATTACK;
    return out;
}

RastanPlayerAction2State Rastan_PlayerMaintainAttack(
    RastanPlayerAction2State in,
    int16_t ringState45E7)
{
    if (in.action2 != RAST_PLAYER_ACTION2_ATTACK &&
        in.action2 != RAST_PLAYER_ACTION2_ATTACK_UP)
        return in;

    if ((ringState45E7 >= 0 && in.step2 == 0x0008u) || in.step2 == 0x000Eu)
    {
        in.action2 = RAST_PLAYER_ACTION2_NONE;
        in.step2 = 0u;
    }
    return in;
}

static const uint16_t kAttackIndex[7] = {4u,8u,10u,10u,10u,6u,2u};
static const uint16_t kTorsoA[6] = {0u,1u,2u,3u,4u,5u};
static const uint16_t kTorsoB[6] = {0x15u,0x15u,0x15u,0x16u,0x17u,0x18u};
static const uint16_t kUpTorso[7] = {0x1Eu,0x1Fu,0x20u,0x20u,0x20u,0x1Fu,0x1Eu};
static const uint16_t kDownA[4] = {0x1Bu,0x1Cu,0x1Du,0x1Du};
static const uint16_t kDownB[4] = {0x0Cu,0x0Cu,0x21u,0x21u};
static const uint16_t kDownDiscarded[4] = {0x19u,0x1Au,0x1Au,0x1Au};

static int EvenPhase(uint16_t step2, uint16_t max, unsigned *phase)
{
    if ((step2 & 1u) != 0u || step2 > max)
        return 0;
    *phase = (unsigned)(step2 >> 1);
    return 1;
}

static void AddPiece(RastanPlayerTorsoPlan *out, uint16_t shape, int16_t y)
{
    unsigned i = out->pieceCount;
    if (i < 3u)
    {
        out->pieces[i].shape = shape;
        out->pieces[i].xOffset = 0;
        out->pieces[i].yOffset = y;
        out->pieceCount = (uint8_t)(i + 1u);
    }
}

int Rastan_PlayerPlanTorso99E6(
    RastanPlayerAction2State in,
    RastanPlayerTorsoPlan *out)
{
    unsigned p, idxWord;
    if (out == NULL)
        return 0;
    memset(out, 0, sizeof(*out));
    out->state = in;

    switch (in.action2)
    {
    case RAST_PLAYER_ACTION2_NONE:
        AddPiece(out, 0x0000u, 0);
        AddPiece(out, 0x0015u, -15);
        return 1;

    case RAST_PLAYER_ACTION2_ATTACK:
        if (!EvenPhase(in.step2, 0x000Cu, &p))
            return 0;
        idxWord = (unsigned)(kAttackIndex[p] >> 1);
        AddPiece(out, kTorsoA[idxWord], 0);
        AddPiece(out, kTorsoB[idxWord], -15);
        out->state.step2 = (uint16_t)(in.step2 + 2u);
        return 1;

    case RAST_PLAYER_ACTION2_ATTACK_UP:
        if (!EvenPhase(in.step2, 0x000Cu, &p))
            return 0;
        AddPiece(out, kUpTorso[p], 0);
        out->state.step2 = (uint16_t)(in.step2 + 2u);
        return 1;

    case RAST_PLAYER_ACTION2_ATTACK_DOWN:
        /* $9A3D clears Action2/STEP2 and falls through to the zero-state draw. */
        out->state.action2 = RAST_PLAYER_ACTION2_NONE;
        out->state.step2 = 0u;
        AddPiece(out, 0x0000u, 0);
        AddPiece(out, 0x0015u, -15);
        return 1;
    default:
        return 0;
    }
}

int Rastan_PlayerPlanFallingTorso991B(
    RastanPlayerAction2State in,
    RastanPlayerTorsoPlan *out)
{
    unsigned p, idxWord;
    if (out == NULL)
        return 0;
    memset(out, 0, sizeof(*out));
    out->state = in;

    switch (in.action2)
    {
    case RAST_PLAYER_ACTION2_NONE:
        AddPiece(out, 0x0000u, 0);
        AddPiece(out, 0x0015u, -15);
        AddPiece(out, 0x000Cu, 0);
        return 1;

    case RAST_PLAYER_ACTION2_ATTACK:
        if (!EvenPhase(in.step2, 0x000Cu, &p))
            return 0;
        idxWord = (unsigned)(kAttackIndex[p] >> 1);
        AddPiece(out, kTorsoA[idxWord], 0);
        AddPiece(out, kTorsoB[idxWord], -15);
        AddPiece(out, 0x000Cu, 0);
        out->state.step2 = (uint16_t)(in.step2 + 2u);
        return 1;

    case RAST_PLAYER_ACTION2_ATTACK_UP:
        if (!EvenPhase(in.step2, 0x000Cu, &p))
            return 0;
        AddPiece(out, kUpTorso[p], 0);
        AddPiece(out, 0x000Cu, 0);
        out->state.step2 = (uint16_t)(in.step2 + 2u);
        return 1;

    case RAST_PLAYER_ACTION2_ATTACK_DOWN:
        if (!EvenPhase(in.step2, 0x0006u, &p))
            return 0;
        AddPiece(out, kDownA[p], 0);
        AddPiece(out, kDownB[p], 0);
        /* Shipping loads $99DE,X and then overwrites A with #$001A. */
        out->performedDiscardedLookup = 1u;
        out->discardedLookupValue = kDownDiscarded[p];
        AddPiece(out, 0x001Au, -15);
        /* STEP2 is intentionally not advanced here; $8221 owns it. */
        return 1;
    default:
        return 0;
    }
}
