/*
 CeimGS - Title and attract presentation

 Reconstruct the original title and attract scene routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_title_attract.h"

static const RastanTitleAttractLine kStoryLines[] = {
    {0x0607u, 0x0044u, 0x0050u, "A FOUL DRAGON AND HIS"},
    {0x061Du, 0x003Cu, 0x0060u, "EVIL MINIONS RUN RAMPANT"},
    {0x0636u, 0x003Cu, 0x0070u, "OVER LOGRATH. THE LAND"},
    {0x064Du, 0x003Cu, 0x0080u, "IS FILLED WITH DANGER,"},
    {0x0664u, 0x003Cu, 0x0090u, "THE TIMES ARE HARSH, AND"},
    {0x067Du, 0x003Cu, 0x00A0u, "THE PEOPLE DESPAIR."},
    {0x0691u, 0x0040u, 0x00B8u, "COME... SAVE A KINGDOM."}
};

static const RastanTitleAttractLine kPrompt = {
    0x05C4u, 0x0024u, 0x0030u, "PRESS ANY KEY TO START"
};

static int hooks_0512_valid(const RastanTitleAttractHooks *hooks)
{
    return hooks != 0 && hooks->scoreboard1527 != 0 &&
           hooks->throneWindow0B0B != 0 && hooks->textCFBB != 0 &&
           hooks->publishShadowPalette != 0 && hooks->wait1EAB != 0 &&
           hooks->chronicleHighScore1070 != 0 && hooks->equipmentRoll0BEC != 0 &&
           hooks->runSession00E3 != 0 && hooks->clearShadowPalette != 0;
}

static int hooks_gate_valid(const RastanTitleAttractHooks *hooks)
{
    return hooks != 0 && hooks->titlePresenter06E9 != 0 && hooks->wait1EAB != 0;
}

static RastanTitleAttractResult common_exit(RastanFrontendState *state)
{
    state->c035 = (uint16_t)(state->c035 | 0x0018u);
    state->nextPc = RASTAN_FRONTEND_MENU_PC;
    return RASTAN_TITLE_ATTRACT_EXIT_TO_MENU;
}

static void publish_palette(const RastanTitleAttractHooks *hooks)
{
    hooks->publishShadowPalette(
        0x000206A9u,
        0x00019E00u,
        RASTAN_SHADOW_PALETTE_BYTES,
        hooks->user);
}

const RastanTitleAttractLine *Rastan_TitleAttractStoryLines(size_t *count)
{
    if (count != 0)
        *count = sizeof(kStoryLines) / sizeof(kStoryLines[0]);
    return kStoryLines;
}

RastanTitleAttractLine Rastan_TitleAttractPrompt(void)
{
    return kPrompt;
}

RastanTitleAttractResult Rastan_TitleAttractRun0512(
    RastanFrontendState *state,
    int16_t *dp48,
    const RastanTitleAttractHooks *hooks)
{
    size_t i;

    if (state == 0 || dp48 == 0 || !hooks_0512_valid(hooks))
        return RASTAN_TITLE_ATTRACT_INVALID;

    hooks->scoreboard1527(hooks->user);
    hooks->throneWindow0B0B(0x0006u, 0x0058u, hooks->user);

    hooks->textCFBB(
        kPrompt.pointer, kPrompt.x, kPrompt.y,
        RASTAN_STORY_STYLE, hooks->user);
    for (i = 0u; i < sizeof(kStoryLines) / sizeof(kStoryLines[0]); ++i)
    {
        hooks->textCFBB(
            kStoryLines[i].pointer,
            kStoryLines[i].x,
            kStoryLines[i].y,
            RASTAN_STORY_STYLE,
            hooks->user);
    }

    publish_palette(hooks);

    if (hooks->wait1EAB(RASTAN_PRESENTATION_DELAY, hooks->user) != 0)
        return common_exit(state);

    hooks->chronicleHighScore1070(hooks->user);
    if (hooks->wait1EAB(RASTAN_PRESENTATION_DELAY, hooks->user) != 0)
        return common_exit(state);

    publish_palette(hooks);
    if (hooks->equipmentRoll0BEC(hooks->user) != 0)
        return common_exit(state);

    state->playerMode = RAST_FRONTEND_ONE_PLAYER;
    state->controlTarget = RASTAN_ATTRACT_INPUT_HANDLER_9B95;
    state->dpC0 = RASTAN_ATTRACT_DP_C0;
    hooks->runSession00E3(state, dp48, hooks->user);
    state->dpC0 = RASTAN_NORMAL_DP_C0;

    if (*dp48 < 0)
        return common_exit(state);

    if (!Rastan_FrontendPatchControlTarget(state))
        return RASTAN_TITLE_ATTRACT_INVALID;

    state->c035 = (uint16_t)(state->c035 & 0xFFE7u);
    hooks->clearShadowPalette(
        0u,
        0x00019E00u,
        RASTAN_SHADOW_PALETTE_BYTES,
        hooks->user);
    state->nextPc = RASTAN_REPEAT_GATE_04F0;
    return RASTAN_TITLE_ATTRACT_REPEAT_GATE;
}

RastanTitleAttractResult Rastan_TitleAttractRunRepeatGate04F0(
    RastanFrontendState *state,
    const RastanTitleAttractHooks *hooks)
{
    if (state == 0 || !hooks_gate_valid(hooks))
        return RASTAN_TITLE_ATTRACT_INVALID;

    state->c035 = (uint16_t)(state->c035 & 0xFFE7u);
    hooks->titlePresenter06E9(hooks->user);

    if (hooks->wait1EAB(RASTAN_PRESENTATION_DELAY, hooks->user) != 0)
        return common_exit(state);

    state->nextPc = RASTAN_STORY_ATTRACT_0512;
    return RASTAN_TITLE_ATTRACT_REENTER_0512;
}
