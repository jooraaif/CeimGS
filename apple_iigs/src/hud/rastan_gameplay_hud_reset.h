/*
 CeimGS - Gameplay HUD initialization interface

 Types and declarations for gameplay hud initialization.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_GAMEPLAY_HUD_RESET_H
#define RASTAN_GAMEPLAY_HUD_RESET_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_GAMEPLAY_HUD_C035 = 0xE0C035u,
    RASTAN_GAMEPLAY_HUD_C068 = 0xE0C068u
};

typedef uint8_t (*RastanGameplayHudRead8)(uint32_t address, void *user);
typedef void (*RastanGameplayHudWrite8)(uint32_t address, uint8_t value, void *user);
typedef void (*RastanGameplayHudSubservice)(void *user);

typedef struct RastanGameplayHudIo
{
    RastanGameplayHudRead8 read8;
    RastanGameplayHudWrite8 write8;
    void *memoryUser;
    RastanGameplayHudSubservice healthDisplay1804;
    RastanGameplayHudSubservice livesRoundDisplay0AC0;
    void *serviceUser;
} RastanGameplayHudIo;

typedef struct RastanGameplayHudState
{
    uint16_t health;
    uint16_t dp46;
} RastanGameplayHudState;

bool Rastan_GameplayHudReset(
    const RastanGameplayHudIo *io,
    RastanGameplayHudState *state);

#ifdef __cplusplus
}
#endif

#endif
