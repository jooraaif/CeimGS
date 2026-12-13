/*
 CeimGS - Original player action states interface

 Types and declarations for original player action states.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_RETAIL_STATES_H
#define RASTAN_PLAYER_RETAIL_STATES_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_player_dispatch.h"
#include "rastan_player_ground.h"
#include "rastan_player_aux_terrain.h"
#include "rastan_player_locomotion.h"

#define RASTAN_PLAYER_STATE_12_ADDR 0x029322u
#define RASTAN_PLAYER_STATE_14_ADDR 0x0293B5u
#define RASTAN_PLAYER_STATE_16_ADDR 0x0293D2u
#define RASTAN_PLAYER_STATE_18_ADDR 0x029398u
#define RASTAN_PLAYER_STATE_1A_ADDR 0x0293EFu
#define RASTAN_PLAYER_STATE_1C_ADDR 0x0294A0u
#define RASTAN_PLAYER_STATE_1E_ADDR 0x02928Au
#define RASTAN_PLAYER_STATE_20_ADDR 0x0292CDu

/* Evidence-grade semantic aliases; raw enum values remain canonical. */
#define RASTAN_PLAYER_ATTR0800_TRAVERSE   RASTAN_PLAYER_RAW_12
#define RASTAN_PLAYER_ATTR0100_HAZARD     RASTAN_PLAYER_RAW_14
#define RASTAN_PLAYER_ATTR0200_HAZARD     RASTAN_PLAYER_RAW_16
#define RASTAN_PLAYER_HIT_REACTION        RASTAN_PLAYER_RAW_18
#define RASTAN_PLAYER_ATTR1000_CLIMB      RASTAN_PLAYER_RAW_1A
#define RASTAN_PLAYER_ROPE_ATTACHED       RASTAN_PLAYER_RAW_1C
#define RASTAN_PLAYER_ATTR0400_LAUNCH_UP  RASTAN_PLAYER_RAW_1E
#define RASTAN_PLAYER_ATTR0400_LAUNCH_FALL RASTAN_PLAYER_RAW_20

typedef enum RastanPlayerRetailStateDisposition
{
    RASTAN_PLAYER_RETAIL_STAY = 0,
    RASTAN_PLAYER_RETAIL_DELEGATE_STAND,
    RASTAN_PLAYER_RETAIL_DELEGATE_JUMP_LAUNCH,
    RASTAN_PLAYER_RETAIL_ENTERED_20_SAME_UPDATE,
    RASTAN_PLAYER_RETAIL_UNSUPPORTED_ACTION
} RastanPlayerRetailStateDisposition;

typedef struct RastanPlayerRetailStateInput
{
    uint16_t action1;
    uint16_t action2;
    uint16_t step1;
    uint16_t face;
    uint16_t posX;
    uint16_t posY;
    uint16_t life;
    int16_t horizontalMomentum; /* player $3151 */
    uint16_t saved31C9;

    uint16_t inputWord;     /* retail $9D2F */
    uint16_t buttonStatus;  /* retail $9D31 */
    uint16_t raw9D2E;       /* intentional odd-word overlap read */
    int16_t rawA4;
    uint16_t raw44;
} RastanPlayerRetailStateInput;

typedef struct RastanPlayerRetailStateResult
{
    RastanPlayerRetailStateDisposition disposition;
    uint16_t action1;
    uint16_t action2;
    uint16_t step1;
    uint16_t face;
    uint16_t posX;
    uint16_t posY;
    uint16_t life;
    int16_t horizontalMomentum;
    uint16_t saved31C9;
    uint16_t effectiveInputWord;

    uint16_t raw48Increment;
    uint16_t aux0400Word;
    uint16_t probe1000Word;
    RastanPlayerGroundProbeResult ground;

    bool requestWrite8B52_8B54_8000;
    bool requestService01B1_5024_C0C0_9000;
    bool requestService01B1_4412_C0C0_0000;
    bool enteredState20ThisUpdate;
} RastanPlayerRetailStateResult;

/* Exact controller-side step for retail-only Action1 values $12..$20. */
RastanPlayerRetailStateResult Rastan_PlayerRetailStateStep(
    const RastanPlayerRetailStateInput *input,
    const RastanTerrainMemory *memory);

#endif
