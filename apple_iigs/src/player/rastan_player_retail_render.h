/*
 CeimGS - Original player rendering interface

 Types and declarations for original player rendering.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_RETAIL_RENDER_H
#define RASTAN_PLAYER_RETAIL_RENDER_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_player_dispatch.h"

#define RASTAN_PLAYER_RENDER_TABLE_ADDR 0x02958Fu
#define RASTAN_PLAYER_RENDER_12_ADDR    0x029683u
#define RASTAN_PLAYER_RENDER_18_ADDR    0x0296A9u
#define RASTAN_PLAYER_RENDER_14_ADDR    0x02972Du
#define RASTAN_PLAYER_RENDER_16_ADDR    0x0297D3u
#define RASTAN_PLAYER_RENDER_1A1C_ADDR  0x029879u
#define RASTAN_PLAYER_RENDER_JUMP_ADDR  0x02966Eu
#define RASTAN_PLAYER_RENDER_FALL_ADDR  0x029668u
#define RASTAN_PLAYER_RENDER_HELPER_99E6 0x0299E6u
#define RASTAN_PLAYER_RENDER_HELPER_8221 0x028221u

typedef struct RastanPlayerDrawCommand
{
    uint16_t shapeWord; /* shape id ORed with FACE exactly as shipping renderer */
    uint16_t x;
    uint16_t y;
} RastanPlayerDrawCommand;

typedef enum RastanPlayerRetailRenderDisposition
{
    RASTAN_PLAYER_RENDER_LOCAL = 0,
    RASTAN_PLAYER_RENDER_DELEGATE_COMMON,
    RASTAN_PLAYER_RENDER_UNSUPPORTED
} RastanPlayerRetailRenderDisposition;

typedef struct RastanPlayerRetailRenderInput
{
    uint16_t action1;
    uint16_t action2;
    uint16_t step1;
    uint16_t step2;
    uint16_t face;
    uint16_t posX;
    uint16_t posY;
} RastanPlayerRetailRenderInput;

typedef struct RastanPlayerRetailRenderResult
{
    RastanPlayerRetailRenderDisposition disposition;
    uint32_t handlerAddress;
    uint32_t delegatedHandlerAddress;

    uint16_t step1;
    uint16_t step2;
    uint16_t drawCount;
    RastanPlayerDrawCommand draws[3];

    bool requestHelper99E6;
    bool requestHelper8221;
    bool temporarilyAdjustPlayerY;
    uint16_t temporaryPlayerY;
    bool temporarilyAdjustPlayerX;
    uint16_t temporaryPlayerX;
} RastanPlayerRetailRenderResult;

/* Exact retail player renderer dispatch word for Action1 $00..$20. */
bool Rastan_PlayerRenderHandlerForAction(
    uint16_t action1,
    uint32_t *outAddress);

/*
 * Exact controller-independent render plan for retail-only Action1 values.
 * $1E and $20 deliberately return DELEGATE_COMMON because shipping reuses the
 * already-common jump/fall renderers at $966E/$9668.
 */
RastanPlayerRetailRenderResult Rastan_PlayerRetailRenderPlan(
    const RastanPlayerRetailRenderInput *input);

#endif
