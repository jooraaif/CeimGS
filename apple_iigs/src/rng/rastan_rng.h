/*
 CeimGS - Random number generator interface

 Random state, clock input and generator declarations.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_RNG_H
#define RASTAN_RNG_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

enum
{
    RASTAN_RNG_WORD_COUNT = 17,
    RASTAN_RNG_CURSOR_FIRST = 0x0002,
    RASTAN_RNG_CURSOR_LAST = 0x0022,
    RASTAN_RNG_SHIPPING_X = 0x0022,
    RASTAN_RNG_SHIPPING_Y = 0x000A,
    RASTAN_RNG_READ_TIME_HEX_SELECTOR = 0x0D03
};

    typedef struct RastanRngState
    {
        uint16_t cursorX;
        uint16_t cursorY;
        uint16_t word[RASTAN_RNG_WORD_COUNT];
        uint16_t lastWord; /* DP $AA mirror */
    } RastanRngState;

    typedef struct RastanRngReadTimeHex
    {
        uint16_t mmss;
        uint16_t yyhh;
        uint16_t mmdd;
        uint16_t dayOfWeek;
    } RastanRngReadTimeHex;

    void Rastan_RngInitShipping(RastanRngState *state);
    uint16_t Rastan_RngNext(RastanRngState *state);
    uint16_t Rastan_RngSeedRaw(RastanRngState *state,
                                uint16_t a,
                                uint16_t x,
                                uint16_t y);
    uint16_t Rastan_RngSeedReadTimeHex(RastanRngState *state,
                                        const RastanRngReadTimeHex *timeHex);

    void Rastan_RngGlobalResetShipping(void);
    uint16_t Rastan_RngGlobalNext(void);
    uint16_t Rastan_RngGlobalCallback(void *user);
    uint16_t Rastan_RngGlobalSeedReadTimeHex(const RastanRngReadTimeHex *timeHex);
    RastanRngState *Rastan_RngGlobalState(void);

#ifdef __cplusplus
}
#endif

#endif
