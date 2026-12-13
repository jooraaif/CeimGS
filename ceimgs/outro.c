/*
 CeimGS - Ending sequence presentation

 Bind the reconstructed ending panorama, shapes, palette and credits.
 See LEGAL.md for copyright and licensing information.
*/

#include "outro.h"
#include "rastan_end_panorama_sources.h"
#include "rastan_end_panorama.h"
#include "rastan_end_initial_screen.h"
#include "rastan_end_shape_register.h"
#include "rastan_end_shapes.h"
#include "rastan_end_credits.h"
#include "rastan_end_credit_pixels.h"
#include "rastan_end_palette.h"
#include "rastan_end_shadow.h"
#include "rastan_end_supervisor.h"
#include "rastan_shape_executor.h"
#include <stdlib.h>
#include <string.h>

struct CeimGSOutro
{
    CeimGSSession *session;
    uint8_t panorama04[65536], panorama05[65536], screen[65536], stack[65536];
    uint8_t workspace[131072];
    RastanShapeCodeBuffer code;
    RastanShapeMaskState masks;
    uint32_t codeAddress[12], nextCode;
    RastanRestoreStackState restore;
    RastanEndSupervisorPlan supervisor;
    RastanEndPaletteRamp palette;
    uint16_t panorama, poseA, poseB, credits, c035;
    unsigned stage, wait, frames, audioForced;
    uint64_t lastAudioSamples, pendingSamples;
};

static int compile_shape(uint16_t token, const uint8_t *record, size_t bytes, void *user)
{
    CeimGSOutro *o = user;
    RastanShapeCompileResult result;
    RastanShapeWorkspace ws = {0};
    RastanShapeMaskState saved = o->masks;

    ws.pixels = o->workspace;
    ws.masks = o->workspace + 65536u;
    ws.capacity = 65536u;
    uint32_t next = o->nextCode;

    if (!Rastan_ShapeCompileRecord(record, bytes, next, &o->masks, &ws, &o->code, &result))
    {
        o->masks = saved;
        next = (next + 65535u) & 0xFF0000u;

        if (!Rastan_ShapeCompileRecord(record, bytes, next, &o->masks, &ws, &o->code, &result))
            return 0;
    }

    if (token >= 12u)
        return 0;

    o->codeAddress[token] = next;
    o->nextCode = result.nextCodeAddress;
    return 1;
}

static int draw_plan(CeimGSOutro *o, const RastanEndShapePlan *plan)
{
    RastanShapeExecMemory memory = {o->screen, sizeof(o->screen), o->stack, sizeof(o->stack)};

    /* END redraws its background before each pose; generated restore entries
     * are discarded at the publication boundary, never replayed over credits. */
    Rastan_RestoreStackInit(&o->restore);

    for (unsigned i = 0u; i < plan->call_count; ++i)
    {
        const RastanEndShapeCall *c = &plan->calls[i];

        if (c->token >= 12u || Rastan_ShapeExecuteGenerated(&o->code, o->codeAddress[c->token],
            c->selector_y, 0x01FFu, &o->restore, &memory, NULL) != RAST_SHAPE_EXEC_OK)
            return 0;
    }

    return 1;
}

static void publish(CeimGSOutro *o, int full)
{
    if (full)
        Rastan_EndPublishFullShr(o->screen, o->session->bankE1, &o->c035);
    else
        Rastan_EndPublishLowerShr(o->screen, o->session->bankE1, &o->c035);
}

CeimGSOutro *CeimGS_OutroBegin(CeimGSSession *session)
{
    RastanEndShapeRegistration registration;
    RastanEndShapePlan pose;
    CeimGSOutro *o = calloc(1u, sizeof(*o));

    if (o == NULL)
        return NULL;

    o->session = session;
    o->code.bytes = malloc(1048576u);
    o->code.capacity = 1048576u;
    o->code.baseAddress = 0x067000u;
    o->nextCode = o->code.baseAddress;

    if (o->code.bytes == NULL || !CeimGS_LoadOutro(session->resources))
        goto fail;

    Rastan_ShapeMaskStateInit(&o->masks);

    uint16_t effects = (uint16_t)(CeimGS_SessionRead8(0x022A23u, session) |
        ((uint16_t)CeimGS_SessionRead8(0x022A24u, session) << 8u));
    uint16_t music = (uint16_t)(CeimGS_SessionRead8(0x022A21u, session) |
        ((uint16_t)CeimGS_SessionRead8(0x022A22u, session) << 8u));

    if (!Rastan_BuildEndSupervisorPlan(effects, music, &o->supervisor) ||
        !Rastan_EndRegisterShapes(session->resources->endOverlay, 21914u, 0u, 0u, 0u,
            compile_shape, o, &registration) ||
        !Rastan_EndBuildPanoramaSources(session->resources->endPicture, 33536u,
            o->panorama04, sizeof(o->panorama04), o->panorama05, sizeof(o->panorama05)) ||
        !Rastan_EndBuildInitialScreen(session->resources->endPicture, 33536u,
            o->panorama04, o->panorama05, o->screen, session->bank01, session->bankE1, &o->panorama))
        goto fail;

    /* Initial-screen owner seeds the upper band in bank01, the panorama in
     * bank00; credits later shadow only bank01 while sprites use bank00. */
    memcpy(o->screen + 0x2000u, session->bank01 + 0x2000u, 72u * 160u);
    Rastan_EndPaletteInit(&o->palette);

    if (!Rastan_BuildEndShapeA(0u, o->poseA, &pose) || !draw_plan(o, &pose))
        goto fail;

    o->poseA = pose.next_state;
    memcpy(session->bankE1 + 0x2000u, session->bank01 + 0x2000u, 72u * 160u);
    publish(o, 0);

    /* END0005..0019 saves both native enable words and temporarily enables
     * the sequence. The modern M mixer toggle still controls audible output. */
    for (unsigned i = 0u; i < 4u; ++i)
        CeimGS_SessionWrite8(0x022A21u + i, 0xFFu, session);

    o->audioForced = 1u;
    session->audioSequenceOverride = 0x0F0F6Fu;
    session->audioSamplesRendered = 0u;
    session->audioSequenceCursor = 0u;
    session->audioSequenceEnded = 0u;

    return o;

fail:
    CeimGS_OutroDestroy(o);
    return NULL;
}

static int step_one(CeimGSOutro *o)
{
    CeimGSSession *s = o->session;
    RastanEndShapePlan pose;
    uint16_t cursor = s->audioSequenceCursor;

    ++o->frames;

    /* Retail END0002..00F0: each stage tests the real DP72 music cursor.
     * A stage's current body executes before its threshold comparison. */
    if (o->stage <= 2u)
    {
        if (o->stage == 0u)
        {
            if (!Rastan_EndPanoramaWindow(o->panorama04, o->panorama05, o->panorama, o->screen) ||
                !Rastan_BuildEndShapeA(0u, o->poseA, &pose))
                return -1;

            o->poseA = pose.next_state;
        }
        else
        {
            if (!Rastan_EndPanoramaStep(o->panorama04, o->panorama05, &o->panorama, o->screen) ||
                !Rastan_BuildEndShapeB(0u, o->poseB, &pose))
                return -1;

            o->poseB = pose.next_state;
        }

        if (o->stage == 2u)
        {
            RastanEndCreditsPlan credits;
            const RastanEndCreditLine *lines = Rastan_EndCreditLines();

            if (!Rastan_BuildEndCreditsStep(o->credits, &credits))
                return -1;

            for (unsigned i = 0u; i < credits.op_count; ++i)
            {
                const RastanEndCreditOp *c = &credits.ops[i];

                if (c->kind == RASTAN_END_CREDIT_OP_RESTORE)
                {
                    if (!Rastan_EndCreditErase(s->bank01, 65536u, c->address, lines[c->line_index].text))
                        return -1;
                }
                else if (!Rastan_EndCreditDraw(s->bank01, 65536u, c->address, c->clip_y,
                    lines[c->line_index].text, o->c035, &o->c035))
                    return -1;
            }

            memcpy(s->bankE1 + 0x2000u, s->bank01 + 0x2000u, 72u * 160u);
        }

        if (!draw_plan(o, &pose))
            return -1;

        publish(o, 0);

        if (o->stage == 2u)
        {
            if (Rastan_EndPaletteStep(&o->palette, o->credits))
            {
                RastanEndPalettePublish colors;
                Rastan_EndPaletteBuildPublish(&o->palette, &colors);

                for (unsigned i = 0u; i < RASTAN_END_PALETTE_WORDS; ++i)
                {
                    s->bankE1[colors.word[i].address] = (uint8_t)colors.word[i].value;
                    s->bankE1[colors.word[i].address + 1u] = (uint8_t)(colors.word[i].value >> 8u);
                }
            }

            ++o->credits;
        }

        if (cursor > o->supervisor.thresholds[o->stage] || s->audioSequenceEnded)
            ++o->stage;
    }
    else if (o->stage == 3u || o->stage == 4u)
    {
        if (!Rastan_EndPanoramaWindow(o->panorama04, o->panorama05, o->panorama, o->screen) ||
            !Rastan_BuildEndShapeSingle(0u, o->stage == 3u ? 8u : 9u, &pose) || !draw_plan(o, &pose))
            return -1;

        publish(o, 0);

        if (o->stage == 4u)
        {
            if (++o->wait >= 3u)
            {
                o->stage = 5u;
                o->wait = 0u;
            }
        }
        else if (cursor > o->supervisor.thresholds[3] || s->audioSequenceEnded)
            o->stage = 4u;
    }
    else if (o->stage == 5u)
    {
        if (!Rastan_EndPanoramaWindow(o->panorama04, o->panorama05, o->panorama, o->screen) ||
            !Rastan_BuildEndShapeTerminalPair(0u, &pose))
            return -1;

        /* Bank01's credit background becomes bank00's upper publication for
         * the final full-screen pair, exactly as END's shadowed screen aliases. */
        memcpy(o->screen + 0x2000u, s->bank01 + 0x2000u, 72u * 160u);

        /* Terminal top shape must be drawn after the upper background copy. */
        if (!draw_plan(o, &pose))
            return -1;

        publish(o, 1);
        o->stage = 6u;
    }
    else if (o->stage == 6u && s->audioSequenceEnded)
    {
        /* $1ED6 waits120 video ticks: six60Hz ticks per100ms draw budget. */
        o->wait += 6u;

        if (o->wait >= o->supervisor.post_wait_delay)
        {
            memset(s->bankE1 + 0x9D00u, 0, 0x300u);
            return 1;
        }
    }

    return 0;
}

int CeimGS_OutroStep(CeimGSOutro *o)
{
    /* Native END is CPU/bus-bound.100ms is a provisional cinematic redraw
     * policy, not a retail timer. Use the actual audio sample clock so Win32
     * timer delivery cannot truncate the35-line crawl against the music. */
    uint64_t now = o->session->audioSamplesRendered;

    if (now < o->lastAudioSamples)
        return -1;

    o->pendingSamples += now - o->lastAudioSamples;
    o->lastAudioSamples = now;

    while (o->pendingSamples >= 2632u)
    { /* 100ms at the existing26320Hz audio clock. */
        o->pendingSamples -= 2632u;
        int result = step_one(o);

        if (result != 0)
            return result;
    }

    return 0;
}

void CeimGS_OutroDestroy(CeimGSOutro *o)
{
    if (o != NULL)
    {
        if (o->audioForced)
        {
            uint16_t music = o->supervisor.saved_music_enable,
                effects = o->supervisor.saved_sound_effects_enable;

            CeimGS_SessionWrite8(0x022A21u, (uint8_t)music, o->session);
            CeimGS_SessionWrite8(0x022A22u, (uint8_t)(music >> 8u), o->session);
            CeimGS_SessionWrite8(0x022A23u, (uint8_t)effects, o->session);
            CeimGS_SessionWrite8(0x022A24u, (uint8_t)(effects >> 8u), o->session);
        }

        free(o->code.bytes);
        free(o);
    }
}

unsigned CeimGS_OutroStage(const CeimGSOutro *o)
{
    return o != NULL ? o->stage : 0u;
}

unsigned CeimGS_OutroCreditScroll(const CeimGSOutro *o)
{
    return o != NULL ? o->credits : 0u;
}
