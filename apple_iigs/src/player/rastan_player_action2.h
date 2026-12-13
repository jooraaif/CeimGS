/*
 CeimGS - Player secondary actions interface

 Types and declarations for player secondary actions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_ACTION2_H
#define RASTAN_PLAYER_ACTION2_H

#include <stdint.h>

enum
{
    RAST_PLAYER_ACTION2_NONE = 0x00,
    RAST_PLAYER_ACTION2_ATTACK = 0x02,
    RAST_PLAYER_ACTION2_ATTACK_UP = 0x04,
    RAST_PLAYER_ACTION2_ATTACK_DOWN = 0x06
};

enum
{
    RAST_PLAYER_BUTTON_ATTACK = 0x8000,
    RAST_PLAYER_DIR_UP = 0x0040,
    RAST_PLAYER_DIR_DOWN = 0x0080,
    RAST_PLAYER_DIR_LEFT = 0x4000,
    RAST_PLAYER_DIR_RIGHT = 0x8000
};

typedef struct RastanPlayerAction2State
{
    uint16_t action2;
    uint16_t step2;
} RastanPlayerAction2State;

typedef struct RastanPlayerAttackStart
{
    uint8_t started;
    uint8_t requestRawService0301B1;
    uint16_t serviceA;
    uint16_t serviceX;
    uint16_t serviceY;
    RastanPlayerAction2State state;
} RastanPlayerAttackStart;

typedef struct RastanPlayerTorsoPiece
{
    uint16_t shape;
    int16_t xOffset;
    int16_t yOffset;
} RastanPlayerTorsoPiece;

typedef struct RastanPlayerTorsoPlan
{
    RastanPlayerAction2State state;
    uint8_t pieceCount;
    RastanPlayerTorsoPiece pieces[3];
    uint8_t performedDiscardedLookup;
    uint16_t discardedLookupValue;
} RastanPlayerTorsoPlan;

/* Shipping $02:9528. */
RastanPlayerAttackStart Rastan_PlayerSelectAttack(
    uint16_t buttonWord,
    uint16_t directionWord,
    uint16_t action1);

/* Shipping $02:950C for Action2 $02/$04; $00 and $06 are no-ops here. */
RastanPlayerAction2State Rastan_PlayerMaintainAttack(
    RastanPlayerAction2State in,
    int16_t ringState45E7);

/* Shipping $02:99E6. Shapes are returned without FACE OR-ing. */
int Rastan_PlayerPlanTorso99E6(
    RastanPlayerAction2State in,
    RastanPlayerTorsoPlan *out);

/* Shipping $02:991B used by FALL/JUMP_DOWN/HIGH_JUMP_DOWN renderers. */
int Rastan_PlayerPlanFallingTorso991B(
    RastanPlayerAction2State in,
    RastanPlayerTorsoPlan *out);

#endif
