/*
 CeimGS - Original random number generation

 Reconstruct the native random state initialization and advancement.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_rng.h"

#include <string.h>

static const uint16_t kShippingWords[RASTAN_RNG_WORD_COUNT] =
{
    0x0001u, 0x0001u, 0x0002u, 0x0003u, 0x0005u, 0x0008u,
    0x000Du, 0x0015u, 0x0036u, 0x004Bu, 0x0081u, 0x00CCu,
    0x0143u, 0x020Fu, 0x0352u, 0x0561u, 0x08B3u
};

static RastanRngState gRng;
static int gRngInitialized;

static int cursor_valid(uint16_t cursor)
{
    return cursor >= RASTAN_RNG_CURSOR_FIRST &&
           cursor <= RASTAN_RNG_CURSOR_LAST &&
           (cursor & 1u) == 0u;
}

static unsigned cursor_index(uint16_t cursor)
{
    return (unsigned)((cursor - 2u) >> 1);
}

static uint16_t cursor_decrement(uint16_t cursor)
{
    cursor = (uint16_t)(cursor - 2u);
    return cursor == 0u ? RASTAN_RNG_CURSOR_LAST : cursor;
}

void Rastan_RngInitShipping(RastanRngState *state)
{
    if (state == 0)
        return;
    state->cursorX = RASTAN_RNG_SHIPPING_X;
    state->cursorY = RASTAN_RNG_SHIPPING_Y;
    memcpy(state->word, kShippingWords, sizeof(kShippingWords));
    state->lastWord = 0u;
}

/* Original $D107 is an additive generator over 17 words. Two even byte
 * cursors walk backwards around the same table; the sum wraps at 16 bits
 * and replaces one entry. Call order matters as much as the seed: another
 * RNG call would shift later encounter choices and item drops. */
uint16_t Rastan_RngNext(RastanRngState *state)
{
    unsigned xi;
    unsigned yi;
    uint16_t value;

    if (state == 0 || !cursor_valid(state->cursorX) || !cursor_valid(state->cursorY))
        return 0u;

    xi = cursor_index(state->cursorX);
    yi = cursor_index(state->cursorY);
    value = (uint16_t)(state->word[xi] + state->word[yi]);
    state->word[xi] = value;
    state->lastWord = value;
    state->cursorX = cursor_decrement(state->cursorX);
    state->cursorY = cursor_decrement(state->cursorY);
    return value;
}

uint16_t Rastan_RngSeedRaw(RastanRngState *state,
                                uint16_t a,
                                uint16_t x,
                                uint16_t y)
{
    uint16_t oddA;

    if (state == 0)
        return a;

    oddA = (uint16_t)(a | 1u);
    state->word[0] = oddA;
    state->word[1] = x;
    state->word[2] = x;
    state->word[3] = y;
    state->word[4] = a;
    state->word[5] = x;
    state->word[6] = y;
    state->word[7] = a;
    state->word[8] = x;
    state->word[9] = y;
    state->word[10] = a;
    state->word[11] = x;
    state->word[12] = y;
    state->word[13] = a;
    state->word[14] = x;
    state->word[15] = y;
    state->word[16] = oddA;
    state->cursorX = RASTAN_RNG_SHIPPING_X;
    state->cursorY = RASTAN_RNG_SHIPPING_Y;
    state->lastWord = 0u;

    /* Seed initialization deliberately consumes two words before use. */
    (void)Rastan_RngNext(state);
    (void)Rastan_RngNext(state);
    return a;
}

uint16_t Rastan_RngSeedReadTimeHex(RastanRngState *state,
                                        const RastanRngReadTimeHex *timeHex)
{
    if (timeHex == 0)
        return 0u;
    return Rastan_RngSeedRaw(state, timeHex->mmss, timeHex->yyhh, timeHex->mmdd);
}

void Rastan_RngGlobalResetShipping(void)
{
    Rastan_RngInitShipping(&gRng);
    gRngInitialized = 1;
}

uint16_t Rastan_RngGlobalNext(void)
{
    if (!gRngInitialized)
        Rastan_RngGlobalResetShipping();
    return Rastan_RngNext(&gRng);
}

uint16_t Rastan_RngGlobalCallback(void *user)
{
    (void)user;
    return Rastan_RngGlobalNext();
}

uint16_t Rastan_RngGlobalSeedReadTimeHex(const RastanRngReadTimeHex *timeHex)
{
    if (!gRngInitialized)
        Rastan_RngGlobalResetShipping();
    return Rastan_RngSeedReadTimeHex(&gRng, timeHex);
}

RastanRngState *Rastan_RngGlobalState(void)
{
    if (!gRngInitialized)
        Rastan_RngGlobalResetShipping();
    return &gRng;
}
