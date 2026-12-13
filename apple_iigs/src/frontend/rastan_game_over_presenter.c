/*
 CeimGS - Game-over presentation

 Reconstruct the native game-over display and scene preparation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_game_over_presenter.h"
#include "rastan_audio_enable_state.h"
#include "rastan_audio_quiesce.h"
#include "rastan_frontend_page_clear.h"
#include "rastan_input_wait.h"
#include "rastan_lzw.h"
#include "rastan_sfx_service.h"
#include "rastan_text_renderer.h"

#include <string.h>

static void text(RastanGameOverText *t, uint16_t addr, uint16_t x, uint16_t y, const char *s)
{
    size_t n = strlen(s);
    memset(t, 0, sizeof(*t));
    t->sourceAddress = addr;
    t->x = x;
    t->y = y;
    if (n > sizeof(t->text) - 1u)
        n = sizeof(t->text) - 1u;
    memcpy(t->text, s, n);
}

int Rastan_GameOverBuildPlan(uint16_t playerIndex,
                                  uint16_t sfxEnableWord,
                                  RastanGameOverPlan *plan)
{
    if (plan == 0 || playerIndex > 1u)
        return 0;
    memset(plan, 0, sizeof(*plan));
    plan->playerIndex = playerIndex;
    text(&plan->player, 0x0863u, 0x0041u, 0x0031u, playerIndex == 0u ? "PLAYER 1" : "PLAYER 2");
    text(&plan->game, 0x086Cu, 0x003Eu, 0x0041u, "GAME");
    text(&plan->over, 0x0871u, 0x0054u, 0x0041u, "OVER");
    plan->bonfireSource = 0xE02000u;
    plan->bonfireDestination = 0x012000u;
    plan->bonfireSourceBank = 0x00E0u;
    plan->bonfireDestinationBank = 0x0001u;
    plan->lowerPageSelfCopyStart = 0x012F00u;
    plan->lowerPageSelfCopyBytes = 0x6E00u;
    plan->paletteCopySource = 0x019E00u;
    plan->paletteCopyDestination = 0xE19E20u;
    plan->paletteCopyBytes = 32u;
    if (sfxEnableWord != RAST_AUDIO_DISABLED_WORD)
    {
        plan->audioQuiesceBeforeWait = 1;
        plan->waitCount = RASTAN_GAME_OVER_SFX_WAIT;
    }
    else
    {
        plan->audioQuiesceBeforeWait = 0;
        plan->waitCount = RASTAN_GAME_OVER_LONG_WAIT;
    }
    return 1;
}

int Rastan_GameOverRun(uint16_t playerIndex,
                            uint16_t sfxEnableWord,
                            uint16_t *rawE0C035,
                            uint16_t *rawE0C068,
                            const RastanGameOverHooks *hooks)
{
    RastanGameOverPlan plan;
    uint16_t savedC068;
    void *u = hooks != 0 ? hooks->user : 0;
    if (rawE0C035 == 0 || rawE0C068 == 0 || !Rastan_GameOverBuildPlan(playerIndex, sfxEnableWord, &plan))
        return 0;

    *rawE0C035 = (uint16_t)(*rawE0C035 & 0xFFE7u);
    if (hooks && hooks->pageClear297B)
        hooks->pageClear297B(u);
    if (hooks && hooks->setupHardwareScbs)
        hooks->setupHardwareScbs(&plan, u);
    *rawE0C035 = (uint16_t)(*rawE0C035 | 0x0018u);

    savedC068 = *rawE0C068;
    *rawE0C068 = (uint16_t)(*rawE0C068 & 0xFFCFu);
    if (hooks && hooks->presentBonfire2B29)
        hooks->presentBonfire2B29(&plan, u);
    *rawE0C068 = savedC068;
    *rawE0C035 = (uint16_t)(*rawE0C035 & 0xFFE7u);

    if (hooks && hooks->selfCopyLowerPage)
        hooks->selfCopyLowerPage(&plan, u);
    if (hooks && hooks->drawTextCFBB)
    {
        hooks->drawTextCFBB(&plan.player, u);
        hooks->drawTextCFBB(&plan.game, u);
        hooks->drawTextCFBB(&plan.over, u);
    }
    if (hooks && hooks->sampledSfx030087)
        hooks->sampledSfx030087(RASTAN_GAME_OVER_SFX_A,
                                RASTAN_GAME_OVER_SFX_X,
                                RASTAN_GAME_OVER_SFX_Y,
                                u);
    if (hooks && hooks->copyPalette)
        hooks->copyPalette(&plan, u);
    if (plan.audioQuiesceBeforeWait && hooks && hooks->audioQuiesce02270C)
        hooks->audioQuiesce02270C(u);
    if (hooks && hooks->wait1EB0)
        (void)hooks->wait1EB0(plan.waitCount, u); /* shipping ignores Carry */
    if (hooks && hooks->cleanupShadowScbs)
        hooks->cleanupShadowScbs(&plan, u);
    *rawE0C035 = (uint16_t)(*rawE0C035 | 0x0018u);
    return 1;
}


typedef struct RastanGameOverTypedContext
{
    const RastanGameOverTypedBinding *binding;
    uint16_t playerIndex;
    uint16_t sfxEnableWord;
    int ok;
} RastanGameOverTypedContext;

static uint8_t typed_read8(RastanGameOverTypedContext *ctx, uint32_t address)
{
    return ctx->binding->read8(address, ctx->binding->memoryUser);
}

static void typed_write8(RastanGameOverTypedContext *ctx, uint32_t address, uint8_t value)
{
    ctx->binding->write8(address, value, ctx->binding->memoryUser);
}

static void typed_page_clear(void *user)
{
    RastanGameOverTypedContext *ctx = (RastanGameOverTypedContext *)user;
    if (!Rastan_FrontendPageClear297B(ctx->binding->write8, ctx->binding->memoryUser))
        ctx->ok = 0;
}

static void typed_setup_scbs(const RastanGameOverPlan *plan, void *user)
{
    RastanGameOverTypedContext *ctx = (RastanGameOverTypedContext *)user;
    uint32_t a;
    (void)plan;
    for (a = UINT32_C(0xE19DB8); a <= UINT32_C(0xE19DC7); ++a)
        typed_write8(ctx, a, UINT8_C(0x01));
    for (a = UINT32_C(0xE19D00); a <= UINT32_C(0xE19DC7); ++a)
        typed_write8(ctx, a, (uint8_t)(typed_read8(ctx, a) & UINT8_C(0x0F)));
}

static void typed_present_bonfire(const RastanGameOverPlan *plan, void *user)
{
    RastanGameOverTypedContext *ctx = (RastanGameOverTypedContext *)user;
    size_t outSize = 0u;
    size_t srcUsed = 0u;
    size_t i;
    (void)plan;
    if (ctx->binding->decodeScratch == NULL || ctx->binding->decodeScratchSize < 32768u ||
        Rastan_LzwDecodePrefix(ctx->binding->bonfirePacked,
                                   ctx->binding->bonfirePackedSize,
                                   ctx->binding->decodeScratch,
                                   ctx->binding->decodeScratchSize,
                                   &outSize, &srcUsed) != RAST_LZW_OK ||
        outSize != 32768u || srcUsed == 0u) {
        ctx->ok = 0;
        return;
    }
    for (i = 0u; i < outSize; ++i)
        typed_write8(ctx, UINT32_C(0x012000) + (uint32_t)i, ctx->binding->decodeScratch[i]);
}

static void typed_self_copy(const RastanGameOverPlan *plan, void *user)
{
    RastanGameOverTypedContext *ctx = (RastanGameOverTypedContext *)user;
    uint32_t i;
    for (i = 0u; i < plan->lowerPageSelfCopyBytes; ++i)
    {
        uint32_t a = plan->lowerPageSelfCopyStart + i;
        typed_write8(ctx, a, typed_read8(ctx, a));
    }
}

static void typed_draw_text(const RastanGameOverText *textPlan, void *user)
{
    RastanGameOverTypedContext *ctx = (RastanGameOverTypedContext *)user;
    RastanTextRendererIo io;
    uint16_t x = textPlan->x;
    io.read8 = ctx->binding->read8;
    io.write8 = ctx->binding->write8;
    io.user = ctx->binding->memoryUser;

    if (textPlan->sourceAddress == UINT16_C(0x0863)) {
        typed_write8(ctx, UINT32_C(0x02086A), UINT8_C(0xA0));
        typed_write8(ctx, UINT32_C(0x02086B),
                     (uint8_t)(ctx->playerIndex == 0u ? UINT8_C(0xB1) : UINT8_C(0xB2)));
    }

    if (!Rastan_TextRenderCounted(&io, textPlan->sourceAddress, &x,
                                       textPlan->y, ctx->binding->glyphAndMask))
        ctx->ok = 0;

    if (textPlan->sourceAddress == UINT16_C(0x0863)) {
        typed_write8(ctx, UINT32_C(0x02086A), UINT8_C(0xA0));
        typed_write8(ctx, UINT32_C(0x02086B), UINT8_C(0xB1));
    }
}

static void typed_sample_sfx(uint16_t a, uint16_t x, uint16_t y, void *user)
{
    RastanGameOverTypedContext *ctx = (RastanGameOverTypedContext *)user;
    RastanSfxRawAdapter adapter;
    if (ctx->binding->sfxAdapter == NULL || ctx->binding->sfxAdapter->state == NULL)
    {
        ctx->ok = 0;
        return;
    }
    adapter = *ctx->binding->sfxAdapter;
    adapter.gates.raw2A23 = ctx->sfxEnableWord;
    (void)Rastan_SfxSubmit(&adapter, ctx->binding->sfxDcb, a, x, y, NULL);
}

static void typed_copy_palette(const RastanGameOverPlan *plan, void *user)
{
    RastanGameOverTypedContext *ctx = (RastanGameOverTypedContext *)user;
    uint32_t i;
    for (i = 0u; i < plan->paletteCopyBytes; ++i)
        typed_write8(ctx, plan->paletteCopyDestination + i,
                     typed_read8(ctx, plan->paletteCopySource + i));
}

static int typed_audio_progress(RastanGameOverTypedContext *ctx)
{
    if (ctx->binding->progressAudio == NULL)
        return 0;
    return ctx->binding->progressAudio(ctx->binding->audioProgressUser) != 0;
}

static void typed_audio_quiesce(void *user)
{
    RastanGameOverTypedContext *ctx = (RastanGameOverTypedContext *)user;
    RastanAudioQuiescePlan plan;
    RastanAudioSfxStability stability;
    uint32_t steps = 0u;
    if (ctx->binding->audioTransition == NULL || ctx->binding->sfxAdapter == NULL ||
        ctx->binding->sfxAdapter->state == NULL) {
        ctx->ok = 0;
        return;
    }

    Rastan_AudioBeginQuiesce(ctx->binding->audioTransition, &plan);
    while (!Rastan_AudioSequenceIsSettled(ctx->binding->audioTransition))
    {
        if (steps++ >= ctx->binding->maxAudioProgressSteps || !typed_audio_progress(ctx))
        {
            ctx->ok = 0;
            return;
        }
    }

    Rastan_AudioSfxStabilityInit(&stability);
    while (!Rastan_AudioSfxStabilityObserve(&stability, ctx->binding->sfxAdapter->state))
    {
        if (steps++ >= ctx->binding->maxAudioProgressSteps)
        {
            ctx->ok = 0;
            return;
        }
        if (ctx->binding->progressAudio != NULL)
            (void)typed_audio_progress(ctx);
    }
}

static int typed_wait(uint16_t count, void *user)
{
    RastanGameOverTypedContext *ctx = (RastanGameOverTypedContext *)user;
    RastanInputWaitStatus status;
    if (ctx->binding->inputState == NULL || ctx->binding->inputWaitHooks == NULL ||
        ctx->binding->inputWaitResult == NULL || ctx->binding->maxC018Reads == 0u) {
        ctx->ok = 0;
        return 0;
    }
    status = Rastan_WaitInputOrTimeoutBody(count,
                                                ctx->binding->inputState,
                                                ctx->binding->inputWaitHooks,
                                                ctx->binding->maxC018Reads,
                                                ctx->binding->inputWaitResult);
    if (status == RASTAN_INPUT_WAIT_INVALID)
        ctx->ok = 0;
    return status == RASTAN_INPUT_WAIT_EVENT;
}

static void typed_cleanup(const RastanGameOverPlan *plan, void *user)
{
    RastanGameOverTypedContext *ctx = (RastanGameOverTypedContext *)user;
    uint32_t a;
    (void)plan;
    for (a = UINT32_C(0x019D00); a <= UINT32_C(0x019DDF); ++a)
        typed_write8(ctx, a, 0u);
    for (a = UINT32_C(0x019E00); a <= UINT32_C(0x019E1F); ++a)
        typed_write8(ctx, a, 0u);
}

int Rastan_GameOverRunTyped(uint16_t playerIndex,
                                 uint16_t sfxEnableWord,
                                 uint16_t *rawE0C035,
                                 uint16_t *rawE0C068,
                                 const RastanGameOverTypedBinding *binding)
{
    RastanGameOverTypedContext ctx;
    RastanGameOverHooks hooks;
    int ran;

    if (binding == NULL || binding->read8 == NULL || binding->write8 == NULL ||
        binding->bonfirePacked == NULL || binding->bonfirePackedSize == 0u ||
        binding->decodeScratch == NULL || binding->decodeScratchSize < 32768u ||
        binding->sfxAdapter == NULL || binding->audioTransition == NULL ||
        binding->inputState == NULL || binding->inputWaitHooks == NULL ||
        binding->inputWaitResult == NULL || binding->maxC018Reads == 0u ||
        binding->maxAudioProgressSteps == 0u)
        return 0;

    memset(&ctx, 0, sizeof(ctx));
    ctx.binding = binding;
    ctx.playerIndex = playerIndex;
    ctx.sfxEnableWord = sfxEnableWord;
    ctx.ok = 1;

    memset(&hooks, 0, sizeof(hooks));
    hooks.pageClear297B = typed_page_clear;
    hooks.setupHardwareScbs = typed_setup_scbs;
    hooks.presentBonfire2B29 = typed_present_bonfire;
    hooks.selfCopyLowerPage = typed_self_copy;
    hooks.drawTextCFBB = typed_draw_text;
    hooks.sampledSfx030087 = typed_sample_sfx;
    hooks.copyPalette = typed_copy_palette;
    hooks.audioQuiesce02270C = typed_audio_quiesce;
    hooks.wait1EB0 = typed_wait;
    hooks.cleanupShadowScbs = typed_cleanup;
    hooks.user = &ctx;

    ran = Rastan_GameOverRun(playerIndex, sfxEnableWord, rawE0C035, rawE0C068, &hooks);
    return ran && ctx.ok;
}
