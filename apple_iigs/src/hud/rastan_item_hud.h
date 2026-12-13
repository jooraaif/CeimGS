/*
 CeimGS - Item status display interface

 Types and declarations for item status display.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_ITEM_HUD_H
#define RASTAN_ITEM_HUD_H

#include <stdbool.h>
#include <stdint.h>

enum
{
    RASTAN_HUD_C068 = 0xE0C068u,
    RASTAN_HUD_RING_DRAW_PC = 0x4356,
    RASTAN_HUD_NECKLACE_DRAW_PC = 0x4398,
    RASTAN_HUD_ROD_DRAW_PC = 0x43E1,
    RASTAN_HUD_DEFENSE_DRAW_PC = 0x4423,
    RASTAN_HUD_RING_CLEAR_PC = 0x449C,
    RASTAN_HUD_NECKLACE_CLEAR_PC = 0x44BB,
    RASTAN_HUD_ROD_CLEAR_PC = 0x44DE,
    RASTAN_HUD_DEFENSE_CLEAR_PC = 0x44FD
};

typedef uint16_t (*RastanHudRead16)(uint32_t address, void *user);
typedef void (*RastanHudWrite16)(uint32_t address, uint16_t value, void *user);

typedef struct RastanItemHudIo
{
    RastanHudRead16 read16;
    RastanHudWrite16 write16;
    void *user;
} RastanItemHudIo;

uint32_t Rastan_HudDefenseSource(uint16_t mode);

bool Rastan_HudRingDraw(const RastanItemHudIo *io);
bool Rastan_HudNecklaceDraw(const RastanItemHudIo *io);
bool Rastan_HudRodDraw(const RastanItemHudIo *io);
bool Rastan_HudDefenseDraw(const RastanItemHudIo *io, uint16_t mode);

bool Rastan_HudRingClear(const RastanItemHudIo *io);
bool Rastan_HudNecklaceClear(const RastanItemHudIo *io);
bool Rastan_HudRodClear(const RastanItemHudIo *io);
bool Rastan_HudDefenseClear(const RastanItemHudIo *io);

#endif
