/*
 CeimGS - Game session services

 Bind native logical memory, session initialization and reconstructed game services.
 See LEGAL.md for copyright and licensing information.
*/

#include "session.h"
#include <stdlib.h>
#include <string.h>
#include "rastan_gameplay_hud_reset.h"
#include "rastan_hud_text.h"
#include "rastan_numeric_text.h"
#include "progression/rastan_lives_round_hud.h"

/* Translate a native 24-bit bank:offset address into a host-owned buffer.
 * An unmapped bank is an execution-boundary error, not another RAM region
 * that may be silently allocated by a reconstructed routine. */
static uint8_t *bank(CeimGSSession *s, uint32_t address)
{
    switch (address >> 16u)
    {
        case 0u:
            return s->bank00;
        case 1u:
            return s->bank01;
        case 2u:
            return s->resources->resident02;
        case 3u:
            return s->resources->resident03;
        case 0x0Fu:
            return s->resources->endOverlay;
        case 0xE0u:
            return s->resources->artE0;
        case 0xE1u:
            return s->bankE1;
        default:
            ++s->memoryErrors;
            return NULL;
    }
}

uint8_t CeimGS_SessionRead8(uint32_t address, void *user)
{
    uint8_t *b = bank((CeimGSSession *)user, address);

    return b != NULL ? b[address & 65535u] : 0u;
}

void CeimGS_SessionWrite8(uint32_t address, uint8_t value, void *user)
{
    CeimGSSession *s = (CeimGSSession *)user;
    uint8_t *b = bank(s, address);

    if (b == NULL)
        return;

    b[address & 65535u] = value;

    /* Apple IIgs bank-$01 SHR shadowing is controlled by C035 bit 3.
     * Preserve ALL original HUD pixel, palette and SCB writes, not just the
     * MP24 isolated bridge's metadata projection. */
    if (address >= 0x012000u && address < 0x01A000u &&
        (s->resources->artE0[0xC035u] & 8u) == 0u)
        s->bankE1[address & 65535u] = value;
}

static void write16(CeimGSSession *s, uint32_t address, uint16_t value)
{
    CeimGS_SessionWrite8(address, (uint8_t)value, s);
    CeimGS_SessionWrite8(address + 1u, (uint8_t)(value >> 8u), s);
}

static void health_display(void *user)
{
    CeimGSSession *s = (CeimGSSession *)user;
    RastanHealthBarPlan plan;
    size_t i;

    Rastan_HealthBarStep(&s->health, s->newGame.dp44, &plan);

    if (!plan.valid)
    {
        ++s->memoryErrors;
        return;
    }

    for (i = 0u; i < plan.writeCount; ++i)
    {
        CeimGS_SessionWrite8(plan.writes[i].address24, (uint8_t)plan.writes[i].value, s);

        if (plan.writes[i].width == 2u)
            CeimGS_SessionWrite8(plan.writes[i].address24 + 1u, (uint8_t)(plan.writes[i].value >> 8u), s);
    }
}

static int numeric_hud(CeimGSSession *s, const RastanNumericHudField *field)
{
    RastanNumericText text;
    uint8_t counted[6];

    if (!Rastan_FormatU16(field->value, field->rendererY, &text))
        return 0;

    counted[0] = text.length;
    memcpy(counted + 1u, text.text, text.length);

    return Rastan_HudTextRender(s->bankE1, sizeof(s->bankE1), counted,
        (size_t)text.length + 1u, field->x, field->y);
}

int CeimGS_SessionRedrawLives(CeimGSSession *s, uint16_t reserves)
{
    RastanLivesRoundHudPlan plan;

    s->newGame.reserveLives = reserves;
    CeimGS_SessionWrite8(0x022A37u, (uint8_t)reserves, s);
    CeimGS_SessionWrite8(0x022A38u, (uint8_t)(reserves >> 8u), s);

    return Rastan_BuildLivesRoundHudPlan(reserves, s->newGame.phaseIndex, &plan)
        && numeric_hud(s, &plan.reserveLives);
}

static void lives_round_display(void *user)
{
    CeimGSSession *s = (CeimGSSession *)user;
    RastanLivesRoundHudPlan plan;

    if (!Rastan_BuildLivesRoundHudPlan(s->newGame.reserveLives,
        s->newGame.phaseIndex, &plan) || !numeric_hud(s, &plan.reserveLives) ||
        !numeric_hud(s, &plan.round))
        ++s->memoryErrors;
}

static void seed_rng(void *user)
{
    CeimGSSession *s = (CeimGSSession *)user;

    (void)Rastan_RngSeedReadTimeHex(&s->rng, &s->clock);
}

static void reset_hud(void *user)
{
    CeimGSSession *s = (CeimGSSession *)user;
    RastanGameplayHudIo io;
    RastanGameplayHudState hud;

    /* $00E3 has published these words before $017A enters $099D.
     * Keep the original raw DP $68 spelling and the typed reset as producer. */
#define DP(field,address) write16(s,address,s->newGame.field)
#define RES(field,address) write16(s,0x020000u+(address),s->newGame.field)
    DP(dp66,0x66u);
    DP(dp68,0x68u);
    DP(dp28,0x28u);
    DP(dp44,0x44u);
    DP(dpA8,0xA8u);
    DP(dpA4,0xA4u);
    DP(dpA0,0xA0u);
    DP(dpA2,0xA2u);
    DP(scoreLow,0x5Cu);
    DP(scoreHigh,0x5Eu);
    DP(extraLifeProgress,0x64u);
    DP(dp58,0x58u);
    DP(dp5A,0x5Au);
    DP(dpB0,0xB0u);
    DP(dpB2,0xB2u);
    DP(dpAC,0xACu);
    DP(dpAE,0xAEu);
    RES(pollGateWord,0x2A35u);
    RES(phaseIndex,0x2A2Du);
    RES(phaseAuxState,0x2A2Fu);
    RES(equippedWeapon,0x2FE9u);
    RES(reserveLives,0x2A37u);
    RES(playerHealth,0x2BB1u);
    RES(raw2A57,0x2A57u);
    RES(raw2A59,0x2A59u);
    RES(raw45E3,0x45E3u);
    RES(ringTimer,0x45E7u);
    RES(necklaceTimer,0x45E9u);
    RES(rodTimer,0x45EBu);
    RES(activePlayer,0x2A3Du);
    RES(raw2A3F,0x2A3Fu);
    RES(raw2A41,0x2A41u);
    RES(raw2A47,0x2A47u);
    RES(raw2A49,0x2A49u);
    RES(raw2A43,0x2A43u);
    RES(raw2A45,0x2A45u);
    RES(raw2A53,0x2A53u);
    RES(raw2A55,0x2A55u);
    RES(raw2A4B,0x2A4Bu);
    RES(raw2A4D,0x2A4Du);
    RES(raw2A4F,0x2A4Fu);
    RES(raw2A51,0x2A51u);
    RES(credits,0x2A39u);
    RES(raw2A5B,0x2A5Bu);
    RES(raw2A5D,0x2A5Du);
#undef DP
#undef RES

    memset(&io, 0, sizeof(io));
    io.read8 = CeimGS_SessionRead8;
    io.write8 = CeimGS_SessionWrite8;
    io.memoryUser = s;
    io.healthDisplay1804 = health_display;
    io.livesRoundDisplay0AC0 = lives_round_display;
    io.serviceUser = s;

    hud.health = s->newGame.playerHealth;
    hud.dp46 = 0u;
    s->health.health = hud.health;
    s->health.healthCache = (uint16_t)(hud.health - 1u);

    s->hudReady = Rastan_GameplayHudReset(&io, &hud) ? 1 : 0;
    s->newGame.playerHealth = hud.health;
    write16(s, 0x46u, s->health.healthCache);
}

CeimGSSession *CeimGS_CreateSession(CeimGSResources *resources,
    const RastanRngReadTimeHex *clock, uint16_t playerMode,
    uint16_t highScoreLo, uint16_t highScoreHi)
{
    CeimGSSession *s;
    RastanNewGameHooks hooks;

    if (resources == NULL || clock == NULL || playerMode > 1u)
        return NULL;

    s = (CeimGSSession *)calloc(1u, sizeof(*s));
    if (s == NULL)
        return NULL;

    s->resources = resources;
    s->clock = *clock;

    write16(s, 0x022A3Bu, playerMode);
    write16(s, 0x60u, highScoreLo);
    write16(s, 0x62u, highScoreHi);

    Rastan_RngInitShipping(&s->rng);

    memset(&hooks, 0, sizeof(hooks));
    hooks.rawD179 = seed_rng;
    hooks.raw099D = reset_hud;
    hooks.user = s;

    Rastan_NewGameReset(&s->newGame, &hooks);

    if (!s->hudReady || s->memoryErrors != 0u)
    {
        free(s);
        return NULL;
    }

    return s;
}

void CeimGS_DestroySession(CeimGSSession *session)
{
    free(session);
}

int CeimGS_SessionRedrawHud(CeimGSSession *s, uint16_t health, uint16_t reserves)
{
    RastanGameplayHudIo io;
    RastanGameplayHudState hud;

    memset(&io, 0, sizeof(io));
    io.read8 = CeimGS_SessionRead8;
    io.write8 = CeimGS_SessionWrite8;
    io.memoryUser = s;
    io.healthDisplay1804 = health_display;
    io.livesRoundDisplay0AC0 = lives_round_display;
    io.serviceUser = s;

    s->newGame.reserveLives = reserves;
    s->health.health = health;
    s->health.healthCache = (uint16_t)(health - 1u);
    hud.health = health;
    hud.dp46 = s->health.healthCache;

    return Rastan_GameplayHudReset(&io, &hud) && s->memoryErrors == 0u;
}
