/*
 CeimGS - Live gameplay integration

 Coordinate reconstructed actor dispatch, player updates, level progression and rendering.
 See LEGAL.md for copyright and licensing information.
*/

#include "settings.h"
#include "water_animation.h"
#include "rastan_initial_viewport.h"
#include "play.h"
#include "rastan_attract_control.h"
#include "rastan_player_contact_mailbox.h"
#include "effects/rastan_cloud_scheduler.h"
#include "mechanics/rastan_segmented_spear_runtime.h"
#include "enemies/rastan_ground_warrior_scheduler.h"
#include "enemies/rastan_snake_scheduler.h"
#include "enemies/rastan_fish_scheduler.h"
#include "enemies/rastan_dcbskel_scheduler.h"
#include "enemies/rastan_chimera_scheduler.h"
#include "enemies/rastan_many_armed_bug_scheduler.h"
#include "hazards/rastan_stage_orchestration.h"
#include "hazards/rastan_lightning_scheduler.h"
#include "progression/rastan_post_boss_runtime.h"
#include "progression/rastan_progression.h"
#include "items/rastan_item_scheduler.h"
#include "enemies/rastan_enemy_death.h"
#include "enemies/rastan_dcbb_scheduler.h"
#include "enemies/rastan_medusa_scheduler.h"
#include "mechanics/rastan_cyclic_upward_runtime.h"
#include "mechanics/rastan_platform_torch_runtime.h"
#include "mechanics/rastan_stage_motion_runtime.h"
#include "mechanics/rastan_resident_mechanism_runtime.h"
#include <stdlib.h>
#include <string.h>
#include "rastan_anti_piracy_payload.h"
#include "rastan_item_hud.h"
#include "progression/rastan_checkpoints.h"
#include "rastan_session_presentation.h"
#include "rastan_win_keyboard_input.h"
#include "items/rastan_weapon_pickup_scheduler.h"
#include "hazards/rastan_swinging_rope_scheduler.h"
#include "hazards/rastan_exit_setpieces.h"
#include "hazards/rastan_swinging_rope_renderer.h"
#include "rastan_numeric_text.h"
#include "rastan_text_renderer.h"
#include "rastan_player_defense.h"
#include "rastan_terrain.h"
#include "progression/rastan_lives.h"
#include "rastan_throne_blit.h"
#include "rastan_player_hit_pipeline.h"
#include "enemies/rastan_flying_pest_scheduler.h"
#include "enemies/rastan_pursuit_flyer_scheduler.h"
#include "enhanced/winged_man.h"
#include "mechanics/rastan_scheduled_collision.h"
#include "effects/rastan_combat_effects.h"
#include "effects/rastan_impact_runtime.h"
#include "projectiles/rastan_fire_sword_projectile_scheduler.h"

/* Production memory composition, not a 65816 emulator. Code checks consume the
 * unchanged retail images; gameplay uses the existing typed C owners. */
static void fail(CeimGSPlay *p, unsigned error, uint32_t address)
{
    if (p->error == 0u)
    {
        p->error = error;
        p->errorAddress = address;
    }
}

static uint16_t memory_read(uint32_t address, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    CeimGSSession *s = p->session;
    uint16_t value;
    if (Rastan_DcbRawRead16(address, &value))
        return value;
    if (address >= 0x040000u && address + 1u < 0x040000u + sizeof(s->resources->stageSet))
    {
        size_t o = address - 0x040000u;
        return (uint16_t)(s->resources->stageSet[o] | ((uint16_t)s->resources->stageSet[o + 1u] << 8u));
    }
    if ((address >= 0x063000u && address + 1u < 0x067000u) ||
       (address >= 0xE1A000u && address + 1u < 0xE1A000u + s->resources->stage.rowWordCount * 2u))
        return Rastan_StageReadWord24Callback(address, &s->resources->stage);
    if ((address >> 16u) == 6u)
    {
        fail(p, 1u, address);
        return 0u;
    }
    if ((address >> 16u) == 0u || (address >> 16u) == 1u || (address >> 16u) == 2u ||
       (address >> 16u) == 3u || (address >> 16u) == 0xE0u || (address >> 16u) == 0xE1u)
        return (uint16_t)(CeimGS_SessionRead8(address, s) |
                         ((uint16_t)CeimGS_SessionRead8(address + 1u, s) << 8u));
    fail(p, 1u, address);
    return 0u;
}

static uint16_t player_terrain_read(uint32_t address, void *user)
{
    /* Invulnerability covers actor damage only. Preserve lava/water fatal FLG
     * probes so the original player terrain owner depletes health normally. */
    return memory_read(address, user);
}

static void memory_write(uint32_t address, uint16_t value, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    if (Rastan_DcbRawWrite16(address, value))
        return;
    if (address >= 0x063000u && address < 0x065000u && (address & 1u) == 0u)
    {
        p->session->resources->stage.flgCells[(address - 0x063000u) / 2u] = value;
        return;
    }
    CeimGS_SessionWrite8(address, (uint8_t)value, p->session);
    CeimGS_SessionWrite8(address + 1u, (uint8_t)(value >> 8u), p->session);
}

static bool screen_write(uint16_t address, uint16_t value, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    if (address == 65535u)
    {
        fail(p, 2u, address);
        return false;
    }
    p->screen[address] = (uint8_t)value;
    p->screen[address + 1u] = (uint8_t)(value >> 8u);
    return true;
}

static bool integrity_read(void *user, uint8_t bank, uint16_t address, uint16_t *out)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    const uint8_t *bytes = NULL;
    size_t size = 0u, offset = address;
    if (bank == 0u && address >= 0x2000u)
    {
        bytes = p->session->resources->system00;
        size = sizeof(p->session->resources->system00);
        offset -= 0x2000u;
    }
    else if (bank == 2u)
    {
        bytes = p->session->resources->resident02;
        size = 53798u;
    }
    else if (bank == 3u)
    {
        bytes = p->session->resources->resident03;
        size = 65518u;
    }
    if (bytes == NULL || offset + 1u >= size)
    {
        fail(p, 3u, ((uint32_t)bank << 16u) | address);
        return false;
    }
    *out = (uint16_t)(bytes[offset] | ((uint16_t)bytes[offset + 1u] << 8u));
    return true;
}

static uint16_t rng(void *user);
static void sample_input(RastanPlayerMoveInputSample *out, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    if (p->demoActive)
    {
        Rastan_AttractControlSample(&p->player, &p->terrain, rng, p, false,
            p->player.raw44, &p->player.raw48, out);
        return;
    }
    Rastan_WinKeyboardToRetailSample(p->keys, out);
    /* Released $03:0D93 latches a rising button edge; $02:9B7E consumes B2.
     * A held host jump must not relaunch from the raft/rope follow-up state. */
    Rastan_RawInputLatchStep(&p->inputLatch, 0u,
        (out->buttonStatus & 0x4000u) != 0u ? 0x8000u : 0u);
    out->buttonStatus &= 0xBFFFu;
    if ((int16_t)p->inputLatch.b2 < 0)
        out->buttonStatus |= 0x4000u;
    p->inputLatch.b2 = 0u;
    /* Do not carry a held attack through the death/continue/READY sequence.
     * Require a physical release before accepting another sword press. */
    if (p->attackReleaseRequired)
    {
        if ((p->keys & RASTAN_WIN_KEY_ATTACK) != 0u)
            out->buttonStatus &= 0x7FFFu;
        else
            p->attackReleaseRequired = 0u;
    }
    out->buttonStatus = CeimGS_AttackSample(out->buttonStatus, p->singleAttack, p->attackPressed);
    const uint16_t control = memory_read(0x029D2Bu, p);
    if (control == 0x7148u || control == 0x7F24u || control == 0x76C1u || control == 0x7F89u || control == 0x7BFCu || control == 0x8001u)
    {
        /* Released $7148/$76C1 approach right; $7F24/$7F89 approach left. */
        out->paddleHorizontal = (control == 0x7148u || control == 0x76C1u || control == 0x7BFCu) ? 0x5Fu : 0u; out->paddleVertical = 0x20u; out->buttonStatus = 0u;

    }
}

static void sampled_sound(uint16_t a, uint16_t x, uint16_t y, void *user)
{
    CeimGSSession *s = ((CeimGSPlay *)user)->session;
    if (s->sampledSound)
        s->sampledSound(a, x, y, s->waveSoundUser);
    else
        ++((CeimGSPlay *)user)->mutedAudioRequests;
}

static void wave_sound(uint16_t a, uint16_t x, uint16_t y, void *user)
{
    CeimGSSession *s = ((CeimGSPlay *)user)->session;
    ++s->waveSoundRequests;
    if (s->waveSound != NULL)
        s->waveSound(a, x, y, s->waveSoundUser);
}

static void view_sampled(RastanDcbIndex d, uint16_t a, uint16_t x, uint16_t y, void *user)
{ (void)d; sampled_sound(a, x, y, user); }
static void view_wave(RastanDcbIndex d, uint16_t a, uint16_t x, uint16_t y, void *user)
{ (void)d; wave_sound(a, x, y, user); }
static bool camera_step(RastanPlayerMoveState *state, uint16_t offsets[15], uint16_t sizes[15], void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    bool ok;
    /* DP $AA is the same publication for RNG and integrity selector changes. */
    p->integrity.rngScratch = p->session->rng.lastWord;
    ok = Rastan_PlayerCameraTailRunComplete(state, offsets, sizes, &p->camera);
    if (!ok)
        fail(p, 15u, 0x03C867u);
    p->session->rng.lastWord = p->integrity.rngScratch;
    p->viewEvents.viewX = p->camera.virtualX;
    p->viewEvents.viewY = p->camera.virtualY;
    p->session->health.health = state->life;
    return ok;
}

static uint16_t rng(void *user) { return Rastan_RngNext(&((CeimGSPlay *)user)->session->rng); }
/* Each query takes the current player offense and the frame's captured
 * projectiles. Target pose/type is supplied by the particular controller;
 * do not build a second weapon model in the Windows integration layer. */
static void prepare_collision(RastanDcbIndex dcb, const RastanDcbView *v, RastanCollisionInput *input, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    (void)dcb;
    (void)v;
    if (!Rastan_BuildCollisionInput(&p->collision, input))
        fail(p, 4u, 0x023FC1u);
    input->fireSwordSnapshotState = &p->snapshot;
}

static void submit_shape_queue(RastanDcbIndex dcb, RastanShapeId shape, int16_t x, int16_t y, uint16_t selector, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    RastanDrawSubmitStatus status;
    if (!CeimGS_RequireShape(p->session->resources, shape))
    {
        p->errorDcb = dcb;
        p->errorType = Rastan_DcbRead(dcb).type;
        fail(p, 16u, shape);
        return;
    }
    status = Rastan_DrawSubmit(&p->queues,
        p->session->resources->shapeTables.groupBase, shape, (uint16_t)x, (uint16_t)y,
        p->camera.virtualX, p->camera.virtualY, p->pipeline.scrollOffset,
        selector, NULL);
    if (status != RAST_DRAW_QUEUED && status != RAST_DRAW_CLIPPED)
        fail(p, 5u, 0x0234F1u);
}

static void submit_shape(RastanDcbIndex dcb, RastanShapeId shape, int16_t x, int16_t y, void *user)
{ submit_shape_queue(dcb, shape, x, y, Rastan_DrawSelectorForPriority(Rastan_DcbRead(dcb).priority), user); }
static void pickup_shape(RastanDcbIndex dcb, uint16_t shape, int16_t x, int16_t y,
                         const RastanDcbView *v, void *user)
{ (void)v; submit_shape(dcb, shape, x, y, user); }
static void set_weapon(uint16_t value, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    RastanDcbView player = Rastan_DcbRead(0u);
    /* $2FE9 is shared by MOVERASTAN and DODCBS, not two independent stores. */
    p->player.weaponSelector = value; player.xtra1 = value; Rastan_DcbWrite(0u, &player);
}

static void set_duration(uint16_t value, void *user) { ((CeimGSPlay *)user)->player.rawA8 = (int16_t)value; }
/* Retail $02:34E1 allocates the resident two-row shape $98 notice at
 * the current score-source DCB, not necessarily the player. No sound cue. */
static void extra_life(CeimGSPlay *p)
{
    p->engine.reserveLives = (uint16_t)p->score.reserveLives;
    if (!CeimGS_SessionRedrawLives(p->session, p->engine.reserveLives))
        fail(p, 24u, 0x0234B8u);
    /* $34E1 reads the current actor after the reserve-lives redraw. */
    RastanDcbView source = Rastan_DcbRead(p->scoreSourceDcb);
    (void)Rastan_DcbAlloc(0x82u, source.x, source.y);
}

static void publish_award(bool extraLifeGranted, void *user)
{
    CeimGSPlay *p = user;
    /* $349E-$34B8 publish the score and reserves before the HUD/notice. */
    p->engine.reserveLives = (uint16_t)p->score.reserveLives;
    p->session->health.scoreboard.activeScoreLo = (uint16_t)p->score.score;
    p->session->health.scoreboard.activeScoreHi = (uint16_t)(p->score.score >> 16u);
    if (extraLifeGranted)
        extra_life(p);
}

static void award(uint16_t value, void *user)
{
    CeimGSPlay *p = user;
    publish_award(Rastan_AwardScore(&p->score, value,
        (int16_t)p->engine.timer45E9 >= 0) != 0, p);
}

static void persistent_or(uint16_t index, uint16_t mask, void *user)
{
    uint32_t address = 0x0245F1u + index;
    memory_write(address, (uint16_t)(memory_read(address, user) | mask), user);
}

static void set_fire_persistence(uint16_t value, void *user) { memory_write(0x0245F9u, value, user); }
bool CeimGS_ActorPresentationLink(CeimGSActorPresentationSample *now,
    const CeimGSActorPresentationSample *old, unsigned maxDx, unsigned maxDy)
{
    if (now == NULL)
        return false;
    now->previousX = now->x;
    now->previousY = now->y;
    if (old == NULL || now->dcb != old->dcb || now->type != old->type ||
       now->kind != old->kind || now->part != old->part ||
       now->frame != (uint16_t)(old->frame + 1u) ||
       now->timer != (uint16_t)(old->timer - 1u))return false;
    /* Native coordinates wrap at 16 bits. Compare magnitudes in a wider
     * type so the signed minimum can be handled without overflow. */
    const int32_t dx = (int16_t)(now->x - old->x), dy = (int16_t)(now->y - old->y);
    if ((uint32_t)(dx < 0 ? -dx : dx) > maxDx || (uint32_t)(dy < 0 ? -dy : dy) > maxDy)
        return false;
    if (now->kind != CEIMGS_POSE_ACCEPTED)
    {
        /* PREMOVE and private/derived poses are not DCB endpoints.
         * Link native entry to the previous native exit, not the sprite. */
        if (now->timer == 0u || now->timer == 0xFFFFu ||
           now->entryX != old->nativeEndX || now->entryY != old->nativeEndY)return false;
        if (now->kind == CEIMGS_POSE_BODY &&
           (now->entryAction != now->action || now->entryVariant != now->endVariant ||
            now->entryAction != old->action || now->entryVariant != old->endVariant))
            return false; /* Authored attack offsets, landing and teleport tails. */
        if (now->kind == CEIMGS_POSE_SEGMENT &&
           (now->entryAction != now->action ||
            now->end - now->first != old->end - old->first))
            return false; /* Do not slide a newly grown shaft past its base. */
    }
    if (now->type == RAST_GREEN_WARRIOR_TYPE || now->type == RAST_FLYING_PEST_TYPE ||
       now->type == RAST_BAT_TYPE) {
        /* $3807 clears the timer; a new slot can first render before or
         * after the descending timer scan. Do not link either initial
         * value, including the ambiguous native wraparound case. */
        if (now->timer == 0u || now->timer == 0xFFFFu ||
           now->entryX != old->x || now->entryY != old->y)return false;
    }
    if (now->type == RAST_FLYING_PEST_TYPE)
    {
        /* $C26F replaces the wave with raw selector $1A; link its next
         * $18 sample, never the first replacement pose. Fixed pests
         * must also retain their own variant, not another slot occupant. */
        const uint16_t oldVariant = old->entryVariant == 0x1Au ? 0x18u : old->entryVariant;
        if (now->entryVariant == 0x1Au || now->entryVariant != oldVariant ||
           (now->entryVariant != 0u && now->entryVariant != 8u &&
            now->entryVariant != 0x10u && now->entryVariant != 0x18u))
            return false;
    }
    if (now->type == RAST_GREEN_WARRIOR_TYPE)
    {
        /* $9F4E: falling may snap to a tile row and tail-jump to another
         * action. Only the ordinary +6 fall is continuous on this path,
         * including entry from the final fall-start step. */
        if (now->entryAction == RAST_GROUND_WARRIOR_FALL_CONTINUE ||
           (now->entryAction == RAST_GROUND_WARRIOR_FALL_START && now->entryStep >= 4u)) {
            if (now->action != RAST_GROUND_WARRIOR_FALL_CONTINUE || dx != 0 || dy != 6)
                return false;
        }
    }
    now->previousX = old->x;
    now->previousY = old->y;
    return true;
}

/* Capture before the retail draw drain consumes its queues. Keep the prior
 * positions only when the two samples belong to the same phase and life. */
static void capture_scene(const RastanDrawQueues *queues, uint16_t offset, void *user)
{
    CeimGSPlay *p = user;
    CeimGSScene *s = &p->scene;
    int continuous = s->valid && s->phase == p->session->newGame.phaseIndex && s->respawns == p->respawns;
    for (unsigned i = 0u; i < p->pendingColumnCount; ++i)
    {
        CeimGSColumnSample *now = &p->pendingColumns[i];
        now->previousExtension = now->extension;
        if (continuous)
            for (unsigned j = 0u; j < s->columnCount; ++j)
            {
            const CeimGSColumnSample *old = &s->columns[j];
            /* Timer continuity rejects a newly allocated/reused slot. Origin,
             * shape and phase/respawn continuity reject relocation/rebuilds. */
            if (now->dcb == old->dcb && now->x == old->x && now->y == old->y &&
               now->shape == old->shape && now->timer == (uint16_t)(old->timer - 1u))
                now->previousExtension = old->extension;
        }
    }
    for (unsigned i = 0u; i < p->pendingActorCount; ++i)
    {
        CeimGSActorPresentationSample *now = &p->pendingActors[i];
        /* Green $02: leap X +/-4, step-up Y up to eight lines.
         * Fixed pests $00/$08: $C51C can double magnitude 3 to 6.
         * Timed pest $18: tier 2 mask 7 gives 5 per axis.
         * Pursuit flyers retain the native +/-4 envelope. */
        const unsigned maxDx = now->kind != CEIMGS_POSE_ACCEPTED ? now->limitX :
            now->type == RAST_FLYING_PEST_TYPE ?
            ((now->entryVariant < 0x18u) ? 6u : 5u) : 4u;
        const unsigned maxDy = now->kind != CEIMGS_POSE_ACCEPTED ? now->limitY :
            now->type == RAST_GREEN_WARRIOR_TYPE ? 8u : maxDx;
        (void)CeimGS_ActorPresentationLink(now, NULL, maxDx, maxDy);
        if (continuous)
            for (unsigned j = 0u; j < s->actorCount; ++j)
            if (CeimGS_ActorPresentationLink(now, &s->actors[j], maxDx, maxDy))
                break;
    }
    s->actorCount = p->pendingActorCount;
    memcpy(s->actors, p->pendingActors, s->actorCount*sizeof(s->actors[0]));
    s->columnCount = p->pendingColumnCount;
    memcpy(s->columns, p->pendingColumns, s->columnCount*sizeof(s->columns[0]));
    s->previousX = continuous ? s->cameraX : p->camera.virtualX;
    s->previousY = continuous ? s->cameraY : p->camera.virtualY;
    s->cameraX = p->camera.virtualX;
    s->cameraY = p->camera.virtualY;
    s->previousPlayerX = continuous ? s->playerX : p->player.posX;
    s->previousPlayerY = continuous ? s->playerY : p->player.posY;
    s->playerX = p->player.posX;
    s->playerY = p->player.posY;
    s->phase = p->session->newGame.phaseIndex;
    s->respawns = p->respawns;
    s->queues = *queues;
    s->scrollOffset = offset;
    s->valid = 1u;
}

static void rope_render(uint16_t selector, uint16_t x, uint16_t y, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    RastanSwingingRopeRenderResult result;
    if (p->scene.ropeCount < 128u)
    {
        unsigned i = p->scene.ropeCount++;
        p->scene.rope[i].selector = selector;
        p->scene.rope[i].x = x;
        p->scene.rope[i].y = y;
    }
    RastanSwingingRopeRenderStatus status = Rastan_SwingingRopeRender(
        p->session->resources->resident03, 65518u, selector, x, y, p->pipeline.scrollOffset,
        0x01FFu, &p->restore, &p->shapeMemory, &result);
    if (status != RAST_ROPE_RENDER_OK && status != RAST_ROPE_RENDER_REJECTED)
        fail(p, 12u, 0x039A69u);
}

static void allocate_effect(CeimGSPlay *p, uint16_t type, uint16_t x, uint16_t y)
{
    RastanDcbIndex dcb = Rastan_DcbAlloc(type, (int16_t)x, (int16_t)y);
    if (dcb == RASTAN_DCB_INVALID_INDEX)
    {
        fail(p, 14u, 0x023807u);
        return;
    }
    if (type == 0x04u)
    {
        RastanDcbView effect = Rastan_DcbRead(dcb);
        effect.priority = 0u;
        effect.step1 = 0u;
        Rastan_DcbWrite(dcb, &effect);
    }
}

static void incoming_damage(CeimGSPlay *p, RastanIncomingDamageChannel channel,
                            uint16_t damage, uint16_t x, uint16_t y)
{
    RastanDcbView player;
    bool died = false;
    if (p->invulnerable != 0u)
        return;
    /* $38D5 precedes timer load $38D9; $3859 loads it first. */
    if (channel == RAST_DAMAGE_CHANNEL_0C)
        wave_sound(0x481Bu, 0xFFFFu, 0x7F04u, p);
    player = Rastan_DcbRead(0u);
    if ((int16_t)player.timer < 0)
    {
        RastanDefenseResult defense;
        /* $38E1 publishes timer before defense; $3885 after defense/wave. */
        if (channel == RAST_DAMAGE_CHANNEL_0C)
        {
            player.timer = 0x000Fu;
            Rastan_DcbWrite(0u, &player);
        }
        defense = Rastan_ApplyDefense(
            (RastanDefenseMode)memory_read(0x0245E5u, p),
            (int16_t)memory_read(0x0245E3u, p), channel, damage);
        memory_write(0x0245E3u, defense.expired ? 0u : (uint16_t)defense.usesRemaining, p);
        if (defense.expired)
        {
            RastanItemHudIo hud = {memory_read, memory_write, p};
            if (!Rastan_HudDefenseClear(&hud))
                fail(p, 14u, 0x0244FDu);
            memory_write(0x0245E3u, (uint16_t)defense.usesRemaining, p);
        }
        if (channel == RAST_DAMAGE_CHANNEL_0E)
        {
            wave_sound(0x481Bu, 0xFFFFu, 0x7F04u, p);
            player = Rastan_DcbRead(0u);
            player.timer = 0x000Fu;
            Rastan_DcbWrite(0u, &player);
        }
        player = Rastan_DcbRead(0u);
        player.life = Rastan_ApplyPlayerDamage(player.life, defense.damage);
        ++p->playerHits;
        if (player.life == 0u && player.action1 != 0x18u && player.action1 != 0x14u && player.action1 != 0x16u)
        {
            player.action1 = 0x18u;
            player.step1 = 0u;
            p->attackReleaseRequired = 1u;
            died = true;
        }
    }
    else
    {
        /* $38C1/$3943 AND #$001F; DEC belongs to DODCBS. */
        player.timer &= 0x001Fu;
    }
    Rastan_DcbWrite(0u, &player);
    p->player.life = player.life;
    p->player.action1 = player.action1;
    p->player.step1 = player.step1;
    p->session->health.health = player.life;
    /* $38AD/$38B0 or $3921/$3924 are visible before death sound. */
    if (died)
        sampled_sound(0x1000u, 0xFFFFu, 0xFF00u, p);
    if (channel == RAST_DAMAGE_CHANNEL_0C)
        allocate_effect(p, 0x04u, x, y);
}

static void collision_contact(uint16_t damage, void *user)
{ incoming_damage(user, RAST_DAMAGE_CHANNEL_0E, damage, 0u, 0u); }
static void collision_secondary(uint16_t damage, uint16_t x, uint16_t y, void *user)
{ incoming_damage(user, RAST_DAMAGE_CHANNEL_0C, damage, x, y); }
static void collision_spark(uint16_t x, uint16_t y, void *user)
{ allocate_effect(user, 0x08u, x, y); }
static void collision_actions(CeimGSPlay *p, const RastanCollisionActions *actions)
{
    /* Production $3FC1 executes inline; historical deferred inputs
     * retain this consumer. Never dispatch inline actions a second time. */
    if (actions->executedInline)
        return;
    if (actions->requestChannel0EDamage)
        incoming_damage(p, RAST_DAMAGE_CHANNEL_0E, actions->channel0EDamage, 0u, 0u);
    if (actions->requestChannel0CDamage)
        incoming_damage(p, RAST_DAMAGE_CHANNEL_0C, actions->channel0CDamage,
            actions->channel0CImpactX, actions->channel0CImpactY);
    if (actions->spawnTargetHitSpark)
        allocate_effect(p, 0x08u, actions->targetHitSparkX, actions->targetHitSparkY);
}
/* Direct resident mechanisms call $3FC1 with their current DCB selected
 * in $3293. Even when the controller ignores the offensive result, $3FC1
 * owns the target timer, projectile consumption and impact effects. */
static uint16_t mechanism_collision(CeimGSPlay *p, RastanDcbIndex dcb,
    RastanDcbView *target, const RastanCollisionBodyRecord *body)
{
    RastanCollisionInput input = {0};
    RastanCollisionActions actions;
    prepare_collision(dcb, target, &input, p);
    input.targetType = target->type;
    input.targetTimer = target->timer;
    uint16_t result = Rastan_EvaluateCollision(body,
        &g_rastanDisabledSecondaryCollision, &input, &actions);
    Rastan_CollisionImportTargetWrites(dcb, target, &actions);
    collision_actions(p, &actions);
    return result;
}

static void consume_pickup_collision(RastanDcbIndex dcb, RastanDcbView *v, uint16_t result,
                                     const RastanCollisionActions *actions, void *user)
{ (void)dcb; (void)v; (void)result; collision_actions((CeimGSPlay *)user, actions); }
static void consume_pest_collision(RastanDcbIndex dcb, const RastanDcbView *v, uint16_t result,
                                   const RastanCollisionActions *actions, void *user)
{ (void)dcb; (void)v; (void)result; collision_actions((CeimGSPlay *)user, actions); }
static void consume_hazard_collision(RastanDcbIndex dcb, RastanDcbType type, uint16_t result,
                                     const RastanCollisionActions *actions, void *user)
{ (void)dcb; (void)type; (void)result; collision_actions((CeimGSPlay *)user, actions); }
static void actor_score(RastanDcbIndex dcb, uint16_t score, void *user)
{ (void)dcb; award(score, user); ++((CeimGSPlay *)user)->enemyKills; }
static uint16_t pest_tier(void *user) { return ((CeimGSPlay *)user)->engine.dpBA; }
static void hazard_shape(RastanShapeId shape, int16_t x, int16_t y, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    RastanDrawSubmitStatus status;
    if (!CeimGS_RequireShape(p->session->resources, shape))
    {
        fail(p, 16u, shape);
        return;
    }
    status = Rastan_DrawSubmit(&p->queues,
        p->session->resources->shapeTables.groupBase, shape, (uint16_t)x, (uint16_t)y,
        p->camera.virtualX, p->camera.virtualY, p->pipeline.scrollOffset,
        p->actorDrawSelector, NULL);
    if (status != RAST_DRAW_QUEUED && status != RAST_DRAW_CLIPPED)
        fail(p, 5u, 0x0234F1u);
}

static void pursuit_collision(RastanDcbIndex dcb, RastanDcbView *v,
    RastanPursuitCollisionPhase phase, uint16_t result,
    const RastanCollisionActions *actions, void *user)
{ (void)dcb; (void)v; (void)phase; (void)result; collision_actions((CeimGSPlay *)user, actions); }
static void pursuit_destroy(RastanDcbIndex dcb, const RastanDcbView *v, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    RastanDcbView effect = *v;
    if (dcb / 2u < CEIMGS_WING_ACTOR_SLOTS)
    {
        if (v->type == RAST_WINGED_MAN_TYPE)
            p->wingedActors[dcb / 2u].valid = 0u;
        if (v->type == RAST_BAT_TYPE)
            p->harpieActors[dcb / 2u].valid = 0u;
    }
    /* $39E9: no random drop; priority zero, type $06, step zero and
     * immediate $75 draw before the next scheduled effect update. */
    /* $39E9 plays the wave while the original TYPE is still live.
     * $34F1 uses DP42, not the newly stored priority. */
    wave_sound(0x802Du, 0xFFFFu, 0xFF03u, p);
    effect.priority = 0u;
    effect.type = 6u;
    effect.step1 = 0u;
    Rastan_DcbWrite(dcb, &effect);
    submit_shape_queue(dcb, 0x75u, effect.x, effect.y, p->actorDrawSelector, p);
}

static bool enhanced_pursuit_attack(RastanDcbIndex dcb, const RastanDcbView *v, void *user)
{
    CeimGSPlay *p = user;
    const RastanDcbView player = Rastan_DcbRead(0u);
    if (dcb / 2u >= CEIMGS_WING_ACTOR_SLOTS)
        return false;
    CeimGSWingedManActor *actor = v->type == RAST_BAT_TYPE ?
        &p->harpieActors[dcb / 2u]:&p->wingedActors[dcb / 2u];
    return CeimGS_WingedManAdmitAttack(actor, v, &player);
}

static void pursuit_list(CeimGSPlay *p, RastanDcbIndex dcb, uint16_t list,
                         const RastanDcbView *v, int16_t bob)
{
    unsigned guard;
    for (guard = 0u; guard < 32u; ++guard, list = (uint16_t)(list + 6u))
    {
        uint16_t shape = memory_read(0x020000u + list + 4u, p);
        if ((int16_t)shape < 0)
            return;
        submit_shape_queue(dcb, (uint16_t)(shape | v->face),
            (int16_t)((uint16_t)v->x + memory_read(0x020000u + list, p)),
            (int16_t)((uint16_t)v->y + memory_read(0x020000u + list + 2u, p)+(uint16_t)bob),
            p->actorDrawSelector, p);
    }
    fail(p, 17u, 0x020000u + list);
}
/* Capture only the entries appended by one live actor's compositor.
 * A native terminal render (converted to effect) is not a live pose. */
static void record_actor_pose(CeimGSPlay *p, RastanDcbIndex dcb,
    const RastanDcbView *v, unsigned queue, unsigned first, const RastanDcbView *entry)
{
    /* The pest constructor leaves LIFE zero. Its caller proves
     * liveness by the UPDATED result, not a health field. */
    if ((v->type != RAST_FLYING_PEST_TYPE && v->life == 0u) ||
       Rastan_DcbRead(dcb).type != v->type ||
       queue >= RAST_DRAW_QUEUE_COUNT || p->pendingActorCount >= CEIMGS_PRESENTATION_ACTOR_SLOTS ||
       p->queues.countBytes[queue] / 2u <= first)return;
    CeimGSActorPresentationSample *sample = &p->pendingActors[p->pendingActorCount++];
    *sample = (CeimGSActorPresentationSample){0};
    sample->dcb = dcb;
    sample->type = v->type;
    sample->x = (uint16_t)v->x;
    sample->y = (uint16_t)v->y;
    sample->timer = v->timer;
    sample->frame = p->engine.frameCounter;
    sample->action = v->action1;
    if (entry != NULL)
    {
        sample->entryX = (uint16_t)entry->x;
        sample->entryY = (uint16_t)entry->y;
        sample->entryAction = entry->action1;
        sample->entryStep = entry->step1;
        sample->entryVariant = entry->xtra3;
    }
    sample->queue = (uint16_t)queue;
    sample->first = (uint16_t)first;
    sample->end = (uint16_t)(p->queues.countBytes[queue] / 2u);
}

/* New motion owners supply the actual draw anchor and the native entry/exit
 * independently. Only existing queue entries are observed; no extra draws,
 * state writes or scheduler calls occur here. */
static void record_motion_range(CeimGSPlay *p, RastanDcbIndex dcb,
    const RastanDcbView *entry, const RastanDcbView *exit, int16_t x, int16_t y,
    unsigned queue, unsigned first, unsigned end, CeimGSPoseKind kind,
    unsigned part, unsigned maxDx, unsigned maxDy)
{
    if (entry->type != exit->type || Rastan_DcbRead(dcb).type != exit->type ||
       queue >= RAST_DRAW_QUEUE_COUNT || first >= end ||
       end > p->queues.countBytes[queue] / 2u ||
       p->pendingActorCount >= CEIMGS_PRESENTATION_ACTOR_SLOTS)return;
    CeimGSActorPresentationSample *s = &p->pendingActors[p->pendingActorCount++];
    *s = (CeimGSActorPresentationSample){0};
    s->dcb = dcb;
    s->type = exit->type;
    s->timer = exit->timer;
    s->frame = p->engine.frameCounter;
    s->entryX = (uint16_t)entry->x;
    s->entryY = (uint16_t)entry->y;
    s->nativeEndX = (uint16_t)exit->x;
    s->nativeEndY = (uint16_t)exit->y;
    s->entryAction = entry->action1;
    s->action = exit->action1;
    s->entryVariant = entry->action2;
    s->endVariant = exit->action2;
    s->x = (uint16_t)x;
    s->y = (uint16_t)y;
    s->kind = (uint16_t)kind;
    s->part = (uint16_t)part;
    s->limitX = (uint16_t)maxDx;
    s->limitY = (uint16_t)maxDy;
    s->queue = (uint16_t)queue;
    s->first = (uint16_t)first;
    s->end = (uint16_t)end;
}

static void motion_queue_starts(const CeimGSPlay *p, unsigned first[RAST_DRAW_QUEUE_COUNT])
{
    for (unsigned q = 0u; q < RAST_DRAW_QUEUE_COUNT; ++q)
        first[q] = p->queues.countBytes[q] / 2u;
}

static uint16_t motion_token(const CeimGSPlay *p, uint16_t raw)
{
    return (uint16_t)(p->session->resources->shapeTables.groupBase[(raw >> 8u) & 127u] + (raw & 0x80FFu));
}
/* Boss-specific projectile sprites are a prefix of each native queue,
 * never part of the body transform. Their raw shape ranges are disjoint
 * from the corresponding authored boss body lists. */
static void record_body_ranges(CeimGSPlay *p, RastanDcbIndex dcb,
    const RastanDcbView *entry, const RastanDcbView *exit,
    const unsigned first[RAST_DRAW_QUEUE_COUNT], unsigned maxDx, unsigned maxDy,
    uint16_t projectileFirst, uint16_t projectileLast)
{
    const uint16_t lo = motion_token(p, projectileFirst), hi = motion_token(p, projectileLast);
    for (unsigned q = 0u; q < RAST_DRAW_QUEUE_COUNT; ++q)
    {
        unsigned begin = first[q], end = p->queues.countBytes[q] / 2u;
        if (projectileFirst != 0u)
            while (begin < end)
            {
                const uint16_t token = p->queues.entry[q][begin].compiledShapeToken & 0x7FFFu;
                if (token < lo || token > hi)
                    break;
                ++begin;
            }
        record_motion_range(p, dcb, entry, exit, exit->x, exit->y, q, begin, end,
            CEIMGS_POSE_BODY, q + 1u, maxDx, maxDy);
    }
}
/* A private projectile has a stable slot but no DCB of its own. Match its
 * exact submitted origin/token inside this dispatch's queue range.
 * Coincident/ambiguous draws remain discrete rather than guessing ownership. */
static void record_private_shot(CeimGSPlay *p, RastanDcbIndex dcb,
    const RastanDcbView *entry, const RastanDcbView *exit,
    int16_t x, int16_t y, int16_t nextX, int16_t nextY, uint16_t shape,
    unsigned first, unsigned part, unsigned maxDx, unsigned maxDy)
{
    const uint16_t sy = (uint16_t)((uint16_t)y + 24u - p->camera.virtualY);
    const uint16_t dx = (uint16_t)((uint16_t)x - p->camera.virtualX);
    if (sy >= 200u || (dx > 143u && dx < 0xFFF1u))
        return;
    const uint16_t address = (uint16_t)(0x2000u + sy * 160u + dx + 16u - p->pipeline.scrollOffset);
    const uint16_t token = motion_token(p, shape);
    const unsigned end = p->queues.countBytes[0] / 2u;
    unsigned match = end;
    for (unsigned j = first; j < end; ++j)
        if (p->queues.entry[0][j].compiledShapeToken == token &&
           p->queues.entry[0][j].screenAddress == address) {
            if (match != end)
                return;
            match = j;
        }
    if (match == end)
        return;
    RastanDcbView a = *entry, b = *exit;
    a.x = x;
    a.y = y;
    b.x = nextX;
    b.y = nextY;
    record_motion_range(p, dcb, &a, &b, x, y, 0u, match, match + 1u,
        CEIMGS_POSE_PREMOVE, part, maxDx, maxDy);
}

static void pursuit_render(RastanDcbIndex dcb, RastanPursuitFlyerKind kind,
    const RastanPursuitFlyerRenderWork *work, uint16_t flight, uint16_t attack,
    const RastanDcbView *v, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    uint16_t first, second, bobTable;
    (void)work;
    /* $BAF6/$C02D use post-motion X/Y; the $BCEA/$C1E0 pre-motion work
     * record belongs to the scheduler's earlier collision/composition stage. */
    if (kind == RAST_PURSUIT_FLYER_WINGED_MAN)
    {
        first = (v->face & 0x8000u) ? 0xBBA6u : 0xBB96u;
        second = (v->face & 0x8000u) ? 0xBBAEu : 0xBB9Eu;
        bobTable = 0xBCE2u;
    }
    else
    {
        first = 0xC0B8u;
        second = (v->face & 0x8000u) ? 0xC0C8u : 0xC0C0u;
        bobTable = 0xC1D8u;
    }
    {
        int16_t bob = (int16_t)memory_read(0x020000u + bobTable + flight, p);
        uint16_t wings = attack;
        const unsigned queue = p->actorDrawSelector / 2u;
        const unsigned firstEntry = queue < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[queue] / 2u : 0u;
        /* Both pursuit families expose four second-list selectors. Keep
         * their separate native tables; share only the enhanced flap phase. */
        wings = CeimGS_WingedManWingSelector(p->gameplayMode, attack,
            p->engine.frameCounter, dcb);
        /* Body/weapon and attack timing stay native. Enhanced flight only
         * substitutes an authored wing list; preserve retail draw order. */
        pursuit_list(p, dcb, memory_read(0x020000u + first + attack, p), v, bob);
        pursuit_list(p, dcb, memory_read(0x020000u + second + wings, p), v, bob);
        if (kind == RAST_PURSUIT_FLYER_WINGED_MAN)
            submit_shape_queue(dcb, (uint16_t)(0x1007u | v->face), v->x,
                (int16_t)(v->y + bob), p->actorDrawSelector, p);
        if (kind == RAST_PURSUIT_FLYER_WINGED_MAN)
            record_actor_pose(p, dcb, v, queue, firstEntry, NULL);
    }
}

static bool enemy_collision_input(RastanDcbIndex d, const RastanDcbView *v, RastanCollisionInput *in, void *user)
{ prepare_collision(d, v, in, user); return ((CeimGSPlay *)user)->error == 0u; }
/* $39CB is a conversion, not a population release. Shared by resident
 * warriors, Snake, Chimera, Bug and overlay fighters (including Medusa);
 * no score, drop, Rod or sound. */
static void resident_offscreen_effect(CeimGSPlay *p, RastanDcbIndex dcb, uint16_t selector)
{
    RastanDcbView v = Rastan_DcbRead(dcb);
    v.priority = 3u;
    v.type = 6u;
    v.step1 = 0u;
    Rastan_DcbWrite(dcb, &v);
    submit_shape_queue(dcb, 0x75u, v.x, v.y, selector, p);
}

static void resident_offscreen_callback(RastanDcbIndex d, void *user)
{
    CeimGSPlay *p = user;
    resident_offscreen_effect(p, d, p->actorDrawSelector);
}

static void enemy_hurt(RastanDcbIndex d, void *user)
{ (void)d; wave_sound(0x7024u, 0xC0C0u, 0x8001u, user); }
static void fighter_hurt(RastanDcbIndex d, void *user)
{ (void)d; sampled_sound(0x02D4u, 0xFFFFu, 0xFF01u, user); }
static void enemy_death(RastanDcbIndex d, void *user)
{
    CeimGSPlay *p = user;
    RastanDcbView v = Rastan_DcbRead(d);
    int index;
    /* Released $397C: audio, authentic drop roll, Rod publication, then
     * priority-3 explosion. Called after the scheduler publishes its view. */
    p->encounterState.dp68 = 0u; wave_sound(0x802Du, 0xFFFFu, 0xFF03u, p);
    /* Observe the one original $398C RNG call; do not sample again. */
    p->lastRandomDropWord = rng(p); p->lastRandomDropSource = v.type;
    ++p->randomDropRolls;
    index = Rastan_RandomDropIndex(p->lastRandomDropWord);
    if (index >= 0)
    {
        ++p->randomDropSelected[index];
        /* Drop X follows the dying actor; Y snaps to the middle of its
         * 32-pixel terrain row rather than following the death animation. */
        RastanDcbIndex child = Rastan_DcbAlloc(0x5Cu, v.x, (int16_t)(((uint16_t)v.y & 0xFFE0u)+16u));
        if (child != RASTAN_DCB_INVALID_INDEX)
        {
            ++p->randomDropAllocated[index];
            RastanDcbView item = Rastan_DcbRead(child);
            item.priority = 1u;
            item.action1 = (uint16_t)(index * 2);
            item.step1 = 0x78u;
            Rastan_DcbWrite(child, &item);
        }
    }
    /* Record the original enemy TYPE before replacing it with the explosion.
     * The Rod broadcast is consumed on the next simulation frame. */
    if ((int16_t)p->engine.timer45EB >= 0)
        p->engine.rodPendingEnemyType = v.type;
    v.priority = 3u;
    v.type = 6u;
    v.step1 = 0u;
    Rastan_DcbWrite(d, &v);
    submit_shape_queue(d, 0x75u, v.x, v.y, p->actorDrawSelector, p);
}

static void enemy_body(RastanDcbIndex d, RastanShapeId shape, int16_t x, int16_t y, uint16_t face, void *user)
{ submit_shape(d, (uint16_t)(shape | face), x, y, user); }
static void fighter_weapon(RastanDcbIndex d, const RastanDcbbWeaponFrame *f, void *user)
{ if (f->validVariant)submit_shape(d, f->shape, f->drawX, f->drawY, user); }
static void medusa_composite(RastanDcbIndex d, RastanShapeId primary, uint16_t selector, uint16_t face, int16_t x, int16_t y, void *user)
{
    CeimGSPlay *p = user;
    uint16_t list;
    /* Released DCBB $EDD9-$EE43: primary and two table-selected layers. */
    if (selector > 12u || (selector & 1u))
    {
        fail(p, 22u, 0x02EDD9u);
        return;
    }
    list = memory_read(0x02EE54u + selector, p);
    submit_shape(d, (uint16_t)(primary | face), x, y, p);
    submit_shape(d, (uint16_t)(memory_read(0x020000u + list, p) | face), x, (int16_t)(y - 16), p);
    submit_shape(d, (uint16_t)(memory_read(0x020002u + list, p) | face), x, y, p);
}

static void fortress_encounter(const RastanEncounterSpawn *spawn, void *user)
{
    CeimGSPlay *p = user;
    RastanDcbIndex d = RASTAN_DCB_INVALID_INDEX;
    if (spawn->choice.kind == RAST_ENCOUNTER_DCBB_MELEE_CLIMBER)
        d = Rastan_DcbbConstruct((int16_t)spawn->spawnX, (int16_t)spawn->spawnY, (int16_t)p->player.posX, spawn->choice.constructorVariant);
    else if (spawn->choice.kind == RAST_ENCOUNTER_MEDUSA)
        d = Rastan_MedusaConstruct((int16_t)spawn->spawnX, (int16_t)spawn->spawnY, (int16_t)p->player.posX);
    else if (spawn->choice.kind == RAST_ENCOUNTER_GREEN_WARRIOR)
        d = Rastan_GreenWarriorConstruct((int16_t)spawn->spawnX, (int16_t)spawn->spawnY, (int16_t)p->player.posX);
    else if (spawn->choice.kind == RAST_ENCOUNTER_SWORD_WARRIOR)
        d = Rastan_SwordWarriorConstruct((int16_t)spawn->spawnX, (int16_t)spawn->spawnY, (int16_t)p->player.posX);
    else if (spawn->choice.kind == RAST_ENCOUNTER_MANY_ARMED_BUG)
        d = Rastan_ManyArmedBugConstruct((int16_t)spawn->spawnX, (int16_t)spawn->spawnY, (int16_t)p->player.posX);
    else if (spawn->choice.kind == RAST_ENCOUNTER_CHIMERA_KEMMLER)
        d = Rastan_ChimeraConstruct((int16_t)spawn->spawnX, (int16_t)spawn->spawnY, (int16_t)p->player.posX);
    else if (spawn->choice.kind == RAST_ENCOUNTER_SNAKE)
        d = Rastan_SnakeConstruct((int16_t)spawn->spawnX, (int16_t)spawn->spawnY, (int16_t)p->player.posX);
    else if (spawn->choice.kind == RAST_ENCOUNTER_GOAT_MAN)
        d = Rastan_GoatConstruct((int16_t)spawn->spawnX, (int16_t)spawn->spawnY, (int16_t)p->player.posX);
    else if (spawn->choice.kind == RAST_ENCOUNTER_SKELETON)
        d = Rastan_SkeletonConstruct((int16_t)spawn->spawnX, (int16_t)spawn->spawnY, (int16_t)p->player.posX);
    else
    {
        fail(p, 22u, spawn->choice.shippingTarget);
        return;
    }
    if (d != RASTAN_DCB_INVALID_INDEX)
    {
        ++p->encountersSpawned;
        p->lastEncounterClass = spawn->encounterClass;
        p->lastEncounterSlot = spawn->randomSlot;
        p->lastEncounterX = spawn->spawnX;
        p->lastEncounterY = spawn->spawnY;
        if (spawn->encounterClass < 13u)
            ++p->encounterClassAllocated[spawn->encounterClass];
    }
}

static void item_commit(CeimGSPlay *p, const RastanItemEffectState *s)
{
    RastanDcbView player = Rastan_DcbRead(0u);
    p->player.life = s->playerLife;
    p->player.action1 = s->playerAction1;
    p->player.step1 = s->playerStep1;
    player.life = s->playerLife;
    player.action1 = s->playerAction1;
    player.step1 = s->playerStep1;
    Rastan_DcbWrite(0u, &player);
    memory_write(0x0245E3u, s->defenseUses, p);
    memory_write(0x0245E5u, s->defenseMode, p);
    memory_write(0x0245E7u, s->ringState, p);
    p->player.ringState45E7 = (int16_t)s->ringState;
    p->engine.timer45E9 = s->necklaceTimer;
    p->engine.timer45EB = s->rodTimer;
    memory_write(0x0245E9u, s->necklaceTimer, p);
    memory_write(0x0245EBu, s->rodTimer, p);
    p->session->health.health = s->playerLife;
}

static void item_helper(uint16_t address, RastanItemEffectState *s, void *user)
{
    CeimGSPlay *p = user;
    RastanItemHudIo io = {memory_read, memory_write, p}; bool ok = false;
    switch (address)
    {
    case 0x4423u:ok = Rastan_HudDefenseDraw(&io, s->defenseMode); break;
    case 0x4356u:ok = Rastan_HudRingDraw(&io); break;
    case 0x4398u:ok = Rastan_HudNecklaceDraw(&io); break;
    case 0x43E1u:ok = Rastan_HudRodDraw(&io); break;
    default:break;
    }
    if (!ok)
        fail(p, 22u, 0x020000u + address);
}

static void item_publish(RastanItemEffectState *s, void *user)
{ item_commit(user, s); }
static void item_score(uint16_t score, RastanItemEffectState *s, void *user)
{ (void)s; award(score, user); }
static void warrior_collision(RastanDcbIndex d, const RastanDcbView *v, const RastanGroundWarriorCollisionOutcome *r, void *user)
{ consume_pest_collision(d, v, r->resultWord, &r->actions, user); }
/* Forward each actual terrain read exactly once, preserving order and
 * the existing memory owner. Only used by the opt-in warrior trace. */
typedef struct WarriorTraceCapture {
    CeimGSWarriorTerrainTrace sample;
    RastanTerrainMemory source, observed;
} WarriorTraceCapture;
static uint16_t warrior_trace_read(uint32_t address, void *user)
{
    WarriorTraceCapture *t = user;
    uint16_t word = t->source.readWord24(address, t->source.user);
    unsigned i = t->sample.readCount;
    if (i < CEIMGS_WARRIOR_TRACE_READS)
    {
        t->sample.reads[i].address = address;
        t->sample.reads[i].word = word;
        ++t->sample.readCount;
    }
    else
        ++t->sample.readOverflow;
    return word;
}

static void warrior_trace_probe(WarriorTraceCapture *t,
    const RastanTerrainProbeSetup *setup, uint16_t routine,
    int16_t xs, int16_t ys, uint16_t word, int carry, unsigned first)
{
    unsigned i = t->sample.probeCount;
    if (i >= CEIMGS_WARRIOR_TRACE_PROBES)
    {
        ++t->sample.probeOverflow;
        return;
    }
    t->sample.probes[i].setup = *setup;
    t->sample.probes[i].routine = routine;
    t->sample.probes[i].xShift = xs;
    t->sample.probes[i].yShift = ys;
    t->sample.probes[i].word = word;
    t->sample.probes[i].carry = carry;
    t->sample.probes[i].readFirst = first;
    t->sample.probes[i].readEnd = t->sample.readCount;
    ++t->sample.probeCount;
}

static RastanTerrain368CResult warrior_trace_surface(
    const RastanTerrainProbeSetup *setup, int16_t xs, int16_t ys, void *user)
{
    WarriorTraceCapture *t = user;
    unsigned first = t->sample.readCount;
    RastanTerrain368CResult r = Rastan_TerrainPrimitive368C(setup, xs, ys, &t->observed);
    warrior_trace_probe(t, setup, 0x368Cu, xs, ys, r.word, r.carrySet ? 1 : 0, first);
    return r;
}

static uint16_t warrior_trace_clearance36(
    const RastanTerrainProbeSetup *setup, int16_t ys, void *user)
{
    WarriorTraceCapture *t = user;
    unsigned first = t->sample.readCount;
    uint16_t r = Rastan_TerrainPrimitive36F9(setup, ys, &t->observed);
    warrior_trace_probe(t, setup, 0x36F9u, 0, ys, r, -1, first);
    return r;
}

static uint16_t warrior_trace_clearance37(
    const RastanTerrainProbeSetup *setup, int16_t ys, void *user)
{
    WarriorTraceCapture *t = user;
    unsigned first = t->sample.readCount;
    uint16_t r = Rastan_TerrainPrimitive3750(setup, ys, &t->observed);
    warrior_trace_probe(t, setup, 0x3750u, 0, ys, r, -1, first);
    return r;
}

static void warrior_draw(CeimGSPlay *p, RastanDcbIndex d, RastanDcbView *v, uint16_t lower,
                         uint16_t airAttackFrame, CeimGSWarriorTerrainTrace *trace, const RastanDcbView *entry)
{
    uint16_t group = v->type == 2u ? 0x0100u : 0x0200u, upper = group;
    /* submit_shape uses the live DCB priority, not the entry selector. */
    const unsigned queue = Rastan_DrawSelectorForPriority(v->priority) / 2u;
    const unsigned first = queue < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[queue] / 2u : 0u;
    /* Released $A0B9/$A816: two independently queued body layers. */
    if (v->action2 != 0u && v->step2 != 0u && v->step2 <= 9u)
    {
        upper = memory_read(0x020000u + (v->type == 2u ? 0xA1D3u : 0xA843u)+(v->step2 - 1u) * 2u, p);
        if (v->type == 0x1Eu && v->action2 == 6u)
            lower = 0x020Au;
        else if (v->type == 0x1Eu && v->action2 == 4u)
            lower = 0x0209u;
        else if (v->action1 == 0u)
            lower = (uint16_t)(group | 5u);
    }
    if (v->type == RAST_GREEN_WARRIOR_TYPE && airAttackFrame > 0u && airAttackFrame <= 9u)
        upper = memory_read(0x02A1D3u + (airAttackFrame - 1u) * 2u, p);
    if (trace != NULL)
    {
        trace->drew = 1u;
        trace->drawUpper = (uint16_t)(upper | v->face);
        trace->drawLower = (uint16_t)(lower | v->face);
    }
    if (v->type == 2u)
        submit_shape(d, (uint16_t)(upper | v->face), v->x, v->y, p);
    submit_shape(d, (uint16_t)(lower | v->face), v->x, v->y, p);
    if (v->type != 2u)
        submit_shape(d, (uint16_t)(upper | v->face), v->x, v->y, p);
    /* Green is the accepted capture path. Sword uses the stable-state
     * body policy at its complete dispatch boundary. */
    if (v->type == RAST_GREEN_WARRIOR_TYPE)
        record_actor_pose(p, d, v, queue, first, entry);
}

static void bug_draw(CeimGSPlay *p, RastanDcbIndex d, const RastanDcbView *v, uint16_t lower)
{
    uint16_t selector = v->xtra2, list;
    /* Released $B11D/$B332/$B464: base plus five table-positioned pieces. */
    if ((v->action2 == 2u || v->action2 == 6u) && v->step2 > 0u && v->step2 <= 14u)
        selector = memory_read(0x020000u + (v->action2 == 2u ? 0xB595u : 0xB5B1u)+(v->step2 - 1u) * 2u, p);
    if (selector > 24u || (selector & 1u))
    {
        fail(p, 22u, 0x02B464u);
        return;
    }
    list = memory_read(0x02B4F9u + selector, p);
    submit_shape(d, (uint16_t)(lower | v->face), v->x, v->y, p);
    for (unsigned i = 0; i < 5u; ++i)
    {
        uint16_t shape = memory_read(0x020000u + list + i * 2u, p), offset = (uint16_t)(8u - i * 2u);
        int16_t dx = (int16_t)memory_read(0x02B4E5u + offset, p), dy = (int16_t)memory_read(0x02B4EFu + offset, p);
        if ((int16_t)shape < 0)
            continue;
        if ((int16_t)v->face >= 0)
            dx = (int16_t)-dx;
        submit_shape(d, (uint16_t)(shape | v->face), (int16_t)(v->x + dx), (int16_t)(v->y + dy), p);
    }
}

static void cloud_draw(RastanDcbIndex d, const RastanCloudDrawList *draw, void *user)
{
    for (unsigned i = 0; i < draw->count; ++i)
        submit_shape(d, draw->puff[i].shape, draw->puff[i].x, draw->puff[i].y, user);
}

static void cloud_collision(RastanDcbIndex d, RastanDcbView *v, uint16_t hit, const RastanCollisionActions *actions, void *user)
{ consume_pest_collision(d, v, hit, actions, user); }
static bool boss_wave(RastanDcbIndex d, uint16_t a, uint16_t x, uint16_t y, void *user)
{ (void)d; wave_sound(a, x, y, user); return true; }
/* Released DCB2 $F335 supplies this probe, including the velocity-facing
 * six-byte X offset and DP $52=$1A returned as raw DP $0E by $368C. */
static bool slay_ground(RastanDcbIndex d, const RastanDcbView *v, int16_t *raw, void *user)
{
    CeimGSPlay *p = user;
    RastanTerrainProbeSetup setup;
    (void)d;
    setup.anchorX = (int16_t)(v->x + ((int16_t)v->xtra1 < 0 ? -6 : 6));
    setup.anchorY = v->y;
    setup.raw50 = -15;
    setup.raw52 = 26;
    setup.raw54 = -2;
    setup.raw56 = 3;
    *raw = setup.raw52;
    return Rastan_TerrainPrimitive368C(&setup, 0, 0, &p->terrain).carrySet;
}

static uint16_t slay_collision(RastanDcbIndex d, RastanSlayCollisionKind kind,
    RastanDcbView *v, int16_t x, int16_t y, uint16_t step, void *user)
{
    CeimGSPlay *p = user;
    RastanCollisionInput input;
    RastanCollisionActions actions;
    RastanCollisionBodyRecord body = {(uint16_t)x, (uint16_t)y, -2, 3, -15, 20, 8, 4};
    RastanCollisionSecondaryRecord secondary = g_rastanDisabledSecondaryCollision;
    /* DCB2 $F3BC body; $F2CD+$0C*step (+$30 when mirrored) sword;
     * $F508/$F4FC orb. Preserve disabled sword steps and both damage lanes. */
    if (kind == RAST_SLAY_COLLISION_ORB)
    {
        body.bodyLeft = 1;
        body.bodyRight = -1;
        body.bodyTop = -1;
        body.bodyBottom = -1;
        body.contactDamage = 0;
        secondary = (RastanCollisionSecondaryRecord){-3, 3, -7, 8, 0, 0};
    }
    else if (kind == RAST_SLAY_COLLISION_SWORD)
    {
        uint32_t a = 0x02F2CDu + (uint32_t)step * 12u + ((v->face & 0x8000u) ? 48u : 0u);
        secondary.left = (int16_t)memory_read(a, p);
        secondary.right = (int16_t)memory_read(a + 2u, p);
        secondary.top = (int16_t)memory_read(a + 4u, p);
        secondary.bottom = (int16_t)memory_read(a + 6u, p);
        secondary.impactX = (int16_t)memory_read(a + 8u, p);
        secondary.impactY = (int16_t)memory_read(a + 10u, p);
    }
    memset(&input, 0, sizeof(input));
    prepare_collision(d, v, &input, p);
    input.targetType = v ? v->type : SLAY_DCB_TYPE;
    input.targetTimer = v ? v->timer : Rastan_DcbRead(d).timer;
    uint16_t hit = Rastan_EvaluateCollision(&body, &secondary, &input, &actions);
    Rastan_CollisionImportTargetWrites(d, v, &actions);
    collision_actions(p, &actions);
    return hit;
}

static bool slay_draw(RastanDcbIndex d, uint16_t queue, uint16_t shape, int16_t x, int16_t y,
    uint16_t face, RastanSlayCollisionKind part, void *user)
{
    CeimGSPlay *p = user;
    if (part != RAST_SLAY_COLLISION_SWORD)
        submit_shape_queue(d, (uint16_t)(shape | face), x, y, queue, p);
    else
    {
        /* DCB2 $F1E1: secondary selector indexes $F241; each entry is a
         * shape/Y-offset pair, not a complete frame or an X/Y descriptor. */
        uint16_t list = memory_read(0x02F241u + shape, p); unsigned i;
        for (i = 0u; i < 8u; ++i, list = (uint16_t)(list + 4u))
        {
            uint16_t piece = memory_read(0x020000u + list, p);
            if ((int16_t)piece < 0)
                break;
            submit_shape_queue(d, (uint16_t)(piece | face), x,
                (int16_t)(y + (int16_t)memory_read(0x020002u + list, p)), queue, p);
        }
        if (i == 8u)
            fail(p, 23u, 0x02F241u);
    }
    return p->error == 0u;
}

static void slay_kill(RastanDcbIndex d, uint16_t score, void *user)
{
    CeimGSPlay *p = user;
    RastanDcbView v = Rastan_DcbRead(d);
    /* DCB2 $F174/$F3A7: score, $39E9 no-drop conversion, then $4520. */
    actor_score(d, score, p); pursuit_destroy(d, &v, p);
    if (Rastan_PostBossDelaySpawn() == RASTAN_DCB_INVALID_INDEX)
        fail(p, 23u, 0x024520u);
}

static RastanTerrainProbeSetup sym_setup(const RastanDcbView *v)
{
    /* DCB3 $EEA0 */
    RastanTerrainProbeSetup s = {(int16_t)(v->x + ((int16_t)v->xtra1 < 0 ? -8 : 8)), v->y, -15, 39, -2, 3}; return s;
}

static RastanSymRoamGroundResult sym_roam(RastanDcbIndex d, const RastanDcbView *v, void *user)
{
    CeimGSPlay *p = user;
    RastanTerrainProbeSetup s = sym_setup(v);
    RastanTerrainPrimitiveOpsContext t = {p->terrain}; RastanTerrainProbeOps ops = Rastan_TerrainPrimitiveProbeOps(&t);
    (void)d;
    return Rastan_ClassifyGroundA2C9((uint16_t)(v->xtra1 ^ 0x8000u), &s, &ops).a == 1u ? RAST_SYM_ROAM_ADVANCE : RAST_SYM_ROAM_REVERSE;
}

static bool sym_fall(RastanDcbIndex d, const RastanDcbView *v, int16_t *raw, void *user)
{
    CeimGSPlay *p = user;
    RastanTerrainProbeSetup s = sym_setup(v);
    (void)d;
    *raw = 39;
    return Rastan_TerrainPrimitive368C(&s, 0, 0, &p->terrain).carrySet;
}

static uint16_t sym_collision(RastanDcbIndex d, RastanSymCollisionKind kind, uint16_t index,
    RastanDcbView *target, const RastanSymRawWork *w, void *user)
{
    CeimGSPlay *p = user;
    RastanCollisionInput in;
    RastanCollisionActions actions;
    RastanCollisionBodyRecord body = {(uint16_t)w->baseX, (uint16_t)w->baseY, w->word04, w->word06, w->word08, w->word0A, w->damage, w->secondary};
    RastanCollisionSecondaryRecord secondary = g_rastanDisabledSecondaryCollision;
    (void)index;
    if (kind == RAST_SYM_COLLISION_BOLT)
        secondary = (RastanCollisionSecondaryRecord){-1, 1, 0, 10, 0, 0};
    memset(&in, 0, sizeof(in));
    prepare_collision(d, target, &in, p);
    in.targetType = target->type;
    in.targetTimer = target->timer;
    uint16_t hit = Rastan_EvaluateCollision(&body, &secondary, &in, &actions);
    Rastan_CollisionImportTargetWrites(d, target, &actions);
    collision_actions(p, &actions);
    return hit;
}

static bool sym_draw(RastanDcbIndex d, uint16_t queue, uint16_t shape, int16_t x, int16_t y, void *user)
{ CeimGSPlay *p = user; submit_shape_queue(d, shape, x, y, queue, p); return p->error == 0u; }
/* DCB4 $EF8F -> $F22A: five ordered descriptor lists. Each tuple is
 * shape/X/Y, terminated by a negative shape. Face>=0 negates the complete
 * X offset, including the fourth list's $F09E animation displacement. */
static bool dragon_list(CeimGSPlay *p, RastanDcbIndex d, uint16_t queue,
    const RastanDragonPrivate *v, uint16_t list, int16_t extraX)
{
    for (unsigned i = 0u; i < 8u; ++i, list = (uint16_t)(list + 6u))
    {
        uint16_t shape = memory_read(0x020000u + list, p);
        if ((int16_t)shape < 0)
            return p->error == 0u;
        int16_t dx = (int16_t)(memory_read(0x020002u + list, p)+extraX);
        if ((int16_t)v->face >= 0)
            dx = (int16_t)-dx;
        submit_shape_queue(d, (uint16_t)(shape | v->face), (int16_t)(v->x + dx),
            (int16_t)(v->y + (int16_t)memory_read(0x020004u + list, p)), queue, p);
    }
    fail(p, 23u, 0x02F22Au);
    return false;
}

static bool dragon_draw(RastanDcbIndex d, uint16_t queue,
    const RastanDragonPrivate *v, void *user)
{
    CeimGSPlay *p = user;
    return dragon_list(p, d, queue, v, memory_read(0x02F130u + v->renderSelector, p), 0) &&
        dragon_list(p, d, queue, v, memory_read(0x02F0F4u + v->raw0C, p), 0) &&
        dragon_list(p, d, queue, v, memory_read(0x02F0B8u + v->raw0A, p), 0) &&
        dragon_list(p, d, queue, v, memory_read(0x02F1D0u + v->raw0E, p),
            (int16_t)memory_read(0x02F09Eu + v->raw0A, p)) &&
        dragon_list(p, d, queue, v, 0xF0AAu, 0);
}

static uint16_t dragon_evaluate(CeimGSPlay *p, RastanDcbIndex d,
    const RastanCollisionBodyRecord *body)
{
    RastanCollisionInput input;
    RastanCollisionActions actions;
    RastanDcbView target = Rastan_DcbRead(d);
    memset(&input, 0, sizeof(input));
    prepare_collision(d, &target, &input, p);
    input.targetType = target.type;
    input.targetTimer = target.timer;
    uint16_t hit = Rastan_EvaluateCollision(body, &g_rastanDisabledSecondaryCollision, &input, &actions);
    /* Inline collision owns the live lanes; never republish an entry copy. */
    if (!actions.executedInline && actions.setTargetTimer)
    {
        Rastan_CollisionImportTargetWrites(d, &target, &actions);
        Rastan_DcbWrite(d, &target);
    }
    collision_actions(p, &actions);
    return hit;
}

static uint16_t dragon_collision(RastanDcbIndex d, RastanDragonCollisionKind kind,
    const RastanDragonPrivate *v, void *user)
{
    CeimGSPlay *p = user;
    /* $EFE3 primary; $F009 selector table. Both share $F226/$F228=0/8.
     * The scheduler preserves primary damage versus doubled selector damage. */
    RastanCollisionBodyRecord body = {(uint16_t)v->x, (uint16_t)v->y, -12, 12, -49, 8, 0, 8};
    if (kind == RAST_DRAGON_COLLISION_SELECTOR)
    {
        uint32_t a = 0x02F1F2u + (uint32_t)(v->renderSelector & 0xFFFCu) * 2u;
        body.bodyLeft = (int16_t)memory_read(a, p);
        body.bodyRight = (int16_t)memory_read(a + 2u, p);
        body.bodyTop = (int16_t)memory_read(a + 4u, p);
        body.bodyBottom = (int16_t)memory_read(a + 6u, p);
        if ((int16_t)v->face >= 0)
        {
            int16_t left = body.bodyLeft;
            body.bodyLeft = (int16_t)-body.bodyRight;
            body.bodyRight = (int16_t)-left;
        }
    }
    return dragon_evaluate(p, d, &body);
}

static uint16_t dragon_fire_collision(RastanDcbIndex d,
    const RastanDragonFireCollisionWork *v, void *user)
{
    RastanCollisionBodyRecord body = {(uint16_t)v->baseX, (uint16_t)v->baseY,
        v->left, v->right, v->top, v->bottom, v->damage, v->secondary};
    return dragon_evaluate(user, d, &body);
}

static bool dragon_fire_draw(RastanDcbIndex d, uint16_t queue, uint16_t descriptor,
    uint16_t piece, uint16_t shape, int16_t x, int16_t y, void *user)
{ (void)descriptor; (void)piece; return sym_draw(d, queue, shape, x, y, user); }
static void dragon_tail(void *user)
{ (void)user; /* $33F7 is owned by the enclosing production DODCBS traversal. */ }
static void dragon_start_fire(RastanDcbIndex d, void *user)
{ (void)d; sampled_sound(0x0500u, 0xFFFFu, 0xFF02u, user); }
static void dragon_hit(RastanDcbIndex d, void *user)
{ (void)d; wave_sound(0x7024u, 0xC0C0u, 0x8001u, user); }

static int section_special(CeimGSPlay *p)
{
    if (p->session->newGame.phaseIndex == 10u)
    {
        /* Released RASTAN1 $42E9 creates the initial flame/oscillating rock
         * before fixed activation. Bind the existing authored owner. */
        RastanSectionSpecialServices services; RastanSectionSpecialResult result;
        memset(&services, 0, sizeof(services));
        services.rng16 = rng;
        services.rngUser = p;
        return Rastan_SectionSpecialExecute(RAST_SECTION_R4B, 0, &services, &result) == RAST_SECTION_SPECIAL_OK;
    }
    if (p->session->newGame.phaseIndex == 11u)
    {
        RastanSectionSpecialServices services;
        RastanSectionSpecialResult result;
        memset(&services, 0, sizeof(services));
        services.dragon = &p->dragon;
        memset(&p->dragon, 0, sizeof(p->dragon));
        memset(&p->dragonDeath, 0, sizeof(p->dragonDeath));
        memset(&p->dragonScheduler, 0, sizeof(p->dragonScheduler));
        p->dragonScheduler.fireDcb = RASTAN_DCB_INVALID_INDEX;
        p->dragonScheduler.deathDcb = RASTAN_DCB_INVALID_INDEX;
        return Rastan_SectionSpecialExecute(RAST_SECTION_R4C, 0, &services, &result) == RAST_SECTION_SPECIAL_OK;
    }

    if (p->session->newGame.phaseIndex == 2u)
    {
        RastanSectionSpecialServices services;
        RastanSectionSpecialResult result;
        memset(&services, 0, sizeof(services));
        services.gratonKnives = &p->gratonKnives;
        return Rastan_SectionSpecialExecute(RAST_SECTION_R1C, 0, &services, &result) == RAST_SECTION_SPECIAL_OK;
    }
    if (p->session->newGame.phaseIndex == 5u)
    {
        RastanSectionSpecialServices services;
        RastanSectionSpecialResult result;
        memset(&services, 0, sizeof(services));
        services.slayOrbs = &p->slayOrbs;
        memset(&p->slayTarget, 0, sizeof(p->slayTarget));
        return Rastan_SectionSpecialExecute(RAST_SECTION_R2C, 0, &services, &result) == RAST_SECTION_SPECIAL_OK;
    }
    if (p->session->newGame.phaseIndex == 8u || p->session->newGame.phaseIndex == 9u)
    {
        RastanSectionSpecialServices services;
        RastanSectionSpecialResult result;
        memset(&services, 0, sizeof(services));
        memset(&p->symBolts, 0, sizeof(p->symBolts));
        return Rastan_SectionSpecialExecute((RastanSectionIndex)p->session->newGame.phaseIndex, 0, &services, &result) == RAST_SECTION_SPECIAL_OK;
    }
    return 1;
}

static void fish_pose(RastanDcbIndex d, const RastanFishPose *pose, const RastanDcbView *v, void *user)
{ (void)v; submit_shape(d, pose->shape, pose->x, pose->y, user); }
static void fish_collision(RastanDcbIndex d, RastanDcbView *v, uint16_t word, const RastanCollisionActions *actions, void *user)
{ consume_pest_collision(d, v, word, actions, user); }
static void snake_collision(RastanDcbIndex d, RastanSnakeCollisionPath path,
    const RastanDcbView *v, const RastanSnakeCollisionOutcome *out, void *user)
{ (void)d; (void)path; (void)v; collision_actions(user, &out->actions); }
static void snake_shape(RastanShapeId shape, int16_t x, int16_t y, void *user)
{ CeimGSPlay *p = user; submit_shape_queue(0u, shape, x, y, p->actorDrawSelector, p); }
static void snake_killed(RastanDcbIndex d, uint16_t score, void *user)
{ (void)score; enemy_death(d, user); }
static void skeleton_composite(RastanDcbIndex d, RastanShapeId primary, RastanShapeId middle,
    RastanShapeId tail, uint16_t face, int16_t x, int16_t y, void *user)
{
    /* Released DCBSKEL $FD53: three layers share POSX/POSY. */
    submit_shape(d, (uint16_t)(primary | face), x, y, user);
    if (middle)
        submit_shape(d, (uint16_t)(middle | face), x, y, user);
    if (tail)
        submit_shape(d, (uint16_t)(tail | face), x, y, user);
}

static void goat_composite(RastanDcbIndex d, RastanShapeId attack, RastanShapeId base,
    RastanShapeId unused, uint16_t face, int16_t x, int16_t y, void *user)
{
    (void)unused;
    /* Released DCBSKEL $F507-$F52F draws upper/weapon then lower at POSX/Y. */
    submit_shape(d, (uint16_t)(attack | face), x, y, user);
    submit_shape(d, (uint16_t)(base | face), x, y, user);
}

static CeimGSGroundWarriorActor *enhanced_ground_actor(CeimGSPlay *p, RastanDcbIndex dcb, RastanDcbType type)
{
    if (dcb == 0u || (dcb & 1u) != 0u || dcb / 2u >= CEIMGS_WING_ACTOR_SLOTS)
        return NULL;
    if (type == RAST_GREEN_WARRIOR_TYPE)
        return &p->greenActors[dcb / 2u];
    if (type == RAST_SWORD_WARRIOR_TYPE)
        return &p->swordActors[dcb / 2u];
    if (type == RAST_DCBSKEL_SKELETON_TYPE)
        return &p->skeletonActors[dcb / 2u];
    if (type == RAST_SNAKE_TYPE)
        return &p->serpentActors[dcb / 2u];
    if (type == RAST_DCBSKEL_GOAT_MAN_TYPE)
        return &p->goatActors[dcb / 2u];
    return NULL;
}

static bool enhanced_ground_attack(RastanDcbIndex dcb, const RastanDcbView *v, void *user)
{
    CeimGSPlay *p = user;
    const RastanDcbView player = Rastan_DcbRead(0u);
    return CeimGS_GroundWarriorAdmitAttack(enhanced_ground_actor(p, dcb, v->type), v, &player);
}

static bool enhanced_ground_early_attack(RastanDcbIndex dcb, const RastanDcbView *v, void *user)
{
    CeimGSPlay *p = user;
    const RastanDcbView player = Rastan_DcbRead(0u);
    const uint32_t seed = p->enhancedSeed ^
        ((uint32_t)p->respawns*UINT32_C(0x27D4EB2D))^p->session->newGame.phaseIndex;
    return CeimGS_GroundWarriorTryEarlyAttack(enhanced_ground_actor(p, dcb, v->type), v, &player, seed, dcb);
}

static uint16_t enhanced_ground_air_attack(RastanDcbIndex dcb, RastanDcbView *v, void *user)
{
    CeimGSPlay *p = user;
    const RastanDcbView player = Rastan_DcbRead(0u);
    return CeimGS_GroundWarriorCliffAttack(enhanced_ground_actor(p, dcb, v->type), v, &player);
}

static bool enhanced_kemmler_allow(void *user)
{
    return CeimGS_KemmlerAllowAttack(user);
}

static void enhanced_kemmler_fired(RastanDcbIndex parent, RastanDcbIndex child,
    const RastanChimeraFireballSpawn *spawn, void *user)
{
    (void)parent;
    (void)child;
    (void)spawn;
    CeimGS_KemmlerFired(user);
}

static bool enhanced_mantis_attack(RastanDcbIndex dcb, const RastanDcbView *v,
    uint16_t nativeRoll, void *user)
{
    CeimGSPlay *p = user;
    const RastanDcbView player = Rastan_DcbRead(0u);
    const uint32_t seed = p->enhancedSeed ^
        ((uint32_t)p->respawns*UINT32_C(0x27D4EB2D))^p->session->newGame.phaseIndex;
    const int16_t playerDx = p->scene.valid ?
        (int16_t)(p->scene.playerX - p->scene.previousPlayerX):0;
    return dcb / 2u < CEIMGS_WING_ACTOR_SLOTS &&
        CeimGS_MantisAdmitAttack(&p->mantisActors[dcb / 2u], v, &player, nativeRoll, seed, dcb, playerDx);
}

static int actors(CeimGSPlay *p, RastanDcbIndex dcb, RastanDcbType type, uint16_t selector)
{
    /* During DODCBS the permanent slot-zero DCB owns the native player
     * coordinates. The movement mirror imports them only at the frame
     * boundary; do not make actor admission depend on that mirror. */
    const RastanDcbView livePlayer = Rastan_DcbRead(0u);
    p->actorDrawSelector = selector;
    if (type == 2u || type == 0x1Eu)
    {
        RastanGroundWarriorSchedulerContext c;
        RastanTerrainPrimitiveOpsContext t;
        RastanTerrainProbeOps ops;
        RastanGroundWarriorStepResult r;
        RastanDcbView v;
        WarriorTraceCapture capture;
        CeimGSWarriorTerrainTrace *trace = NULL;
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        memset(&c, 0, sizeof(c));
        t.memory = p->terrain;
        ops = Rastan_TerrainPrimitiveProbeOps(&t);
        c.terrainOps = &ops;
        c.terrainMemory = &p->terrain;
        c.playerX = livePlayer.x;
        c.playerY = livePlayer.y;
        if (p->warriorTrace != NULL)
        {
            memset(&capture, 0, sizeof(capture));
            trace = &capture.sample;
            capture.source = p->terrain;
            capture.observed.readWord24 = warrior_trace_read;
            capture.observed.user = &capture;
            ops.surface368C = warrior_trace_surface;
            ops.clearance36F9 = warrior_trace_clearance36;
            ops.clearance3750 = warrior_trace_clearance37;
            ops.user = &capture;
            c.terrainMemory = &capture.observed;
            trace->before = entry;
            trace->player = livePlayer;
            trace->dcb = dcb;
            trace->selector = selector;
            trace->phase = p->session->newGame.phaseIndex;
            trace->frame = p->engine.frameCounter;
            trace->respawns = p->respawns;
            trace->keys = p->keys;
            trace->cameraX = p->camera.virtualX;
            trace->cameraY = p->camera.virtualY;
        }
        c.rng = rng;
        c.rngUser = p;
        c.fireSwordSnapshotState = &p->snapshot;
        c.collisionSharedState = &p->collision;
        c.consumeCollisionResult = warrior_collision;
        c.collisionResultUser = p;
        CeimGSGroundWarriorActor *actor = enhanced_ground_actor(p, dcb, type);
        if (actor && p->gameplayMode == CEIMGS_GAMEPLAY_ENHANCED && !p->demoActive)
        {
            RastanDcbView warrior = entry;
            const uint32_t seed = p->enhancedSeed ^
                ((uint32_t)p->respawns*UINT32_C(0x27D4EB2D))^p->session->newGame.phaseIndex;
            const int16_t playerDx = p->scene.valid ?
                (int16_t)(p->scene.playerX - p->scene.previousPlayerX):0;
            const CeimGSGroundWarriorActor previous = *actor;
            if (type == RAST_GREEN_WARRIOR_TYPE)
                CeimGS_GroundWarriorObserve(p->greenActors, seed, p->engine.frameCounter, dcb, warrior.timer);
            else
                CeimGS_SwordWarriorObserve(p->swordActors, seed, p->engine.frameCounter, dcb, warrior.timer);
            /* If a discontinuous observation discarded the flight owner,
             * do not leave a cliff rise without its native descent. */
            const bool recovered = !actor->cliffFlight &&
                warrior.timer == (uint16_t)(previous.timer - 1u) &&
                CeimGS_GroundWarriorReconcileCliffRise(&previous, &warrior);
            const bool leap = CeimGS_GroundWarriorTryRetreatJump(actor, &warrior, &livePlayer,
                p->camera.virtualX, &ops);
            const bool cliff = !leap && CeimGS_GroundWarriorTryCliffPursuit(actor, &warrior, &livePlayer, &ops);
            if (!leap && !cliff)
                CeimGS_GroundWarriorSteer(actor, &warrior, &livePlayer, p->camera.virtualX, playerDx);
            if (leap || cliff || recovered || warrior.xtra1 != entry.xtra1)
                Rastan_DcbWrite(dcb, &warrior);
            if (type == RAST_GREEN_WARRIOR_TYPE)
            {
                c.cliffLeap = actor->cliffFlight != 0u;
                c.airAttack = enhanced_ground_air_attack;
            }
            c.allowAttack = enhanced_ground_attack;
            c.attackUser = p;
            c.allowEarlyAttack = enhanced_ground_early_attack;
            p->enhancedRulesUsed = 1u;
        }
        r = Rastan_GroundWarriorScheduledStep(dcb, &c);
        v = Rastan_DcbRead(dcb);
        if (actor)
        {
            if (r != RAST_GW_STEP_UPDATED)
                actor->valid = 0u;
            else if (p->gameplayMode == CEIMGS_GAMEPLAY_ENHANCED && !p->demoActive)
            {
                CeimGS_GroundWarriorAttackCompleted(actor, &entry, &v);
                CeimGS_GroundWarriorCliffFinished(actor, &v);
            }
        }
        if (r == RAST_GW_STEP_KILLED)
        {
            actor_score(dcb, type == 2u ? 3u : 1u, p);
            enemy_death(dcb, p);
        }
        else if (r == RAST_GW_STEP_OFFSCREEN)
            resident_offscreen_effect(p, dcb, selector);
        else if (r == RAST_GW_STEP_UPDATED)
            warrior_draw(p, dcb, &v, c.lowerBodyShape, c.airAttackFrame, trace, &entry);
        if (trace != NULL)
        {
            trace->result = (unsigned)r;
            trace->motion = v;
            trace->after = Rastan_DcbRead(dcb);
            p->warriorTrace(trace, p->warriorTraceUser);
        }
        if (r != RAST_GW_STEP_UNSUPPORTED)
        {
            ++p->outdoorSteps;
            return 1;
        }
    }
    if (type == 0x48u)
    {
        RastanFishSchedulerContext c;
        memset(&c, 0, sizeof(c));
        c.prepareCollisionInput = prepare_collision;
        c.collisionInputUser = p;
        c.consumeCollisionResult = fish_collision;
        c.collisionResultUser = p;
        c.submitPose = fish_pose;
        c.poseUser = p;
        c.awardScore = actor_score;
        c.scoreUser = p;
        c.destroy = pursuit_destroy;
        c.destroyUser = p;
        RastanFishScheduledResult result = Rastan_FishScheduledStep(dcb, &c);
        if (result != RAST_FISH_SCHEDULED_UNSUPPORTED)
            ++p->fishSteps;
        return result != RAST_FISH_SCHEDULED_UNSUPPORTED;
    }
    if (type == 0x40u)
    {
        RastanSnakeSchedulerContext c;
        RastanTerrainPrimitiveOpsContext t;
        RastanTerrainProbeOps ops;
        memset(&c, 0, sizeof(c));
        t.memory = p->terrain;
        ops = Rastan_TerrainPrimitiveProbeOps(&t);
        c.terrainOps = &ops;
        c.terrainMemory = &p->terrain;
        c.playerX = livePlayer.x;
        c.playerY = livePlayer.y;
        c.fireSwordSnapshotState = &p->snapshot;
        c.collisionSharedState = &p->collision;
        c.consumeCollisionResult = snake_collision;
        c.collisionResultUser = p;
        c.submitShape = snake_shape;
        c.shapeUser = p;
        c.killed = snake_killed;
        c.killedUser = p;
        c.awardScore = actor_score;
        c.scoreUser = p;
        c.rng = rng;
        c.rngUser = p;
        c.offscreen = resident_offscreen_callback;
        c.offscreenUser = p;
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        CeimGSGroundWarriorActor *actor = enhanced_ground_actor(p, dcb, type);
        const bool enhanced = actor && p->gameplayMode == CEIMGS_GAMEPLAY_ENHANCED && !p->demoActive;
        if (enhanced)
        {
            RastanDcbView snake = entry;
            const uint32_t seed = p->enhancedSeed ^
                ((uint32_t)p->respawns*UINT32_C(0x27D4EB2D))^p->session->newGame.phaseIndex;
            const int16_t playerDx = p->scene.valid ?
                (int16_t)(p->scene.playerX - p->scene.previousPlayerX):0;
            CeimGS_SerpentObserve(p->serpentActors, seed, p->engine.frameCounter, dcb, snake.timer);
            const bool leap = CeimGS_GroundWarriorTryRetreatJump(actor, &snake, &livePlayer, p->camera.virtualX, &ops);
            if (!leap)
                CeimGS_GroundWarriorSteer(actor, &snake, &livePlayer, p->camera.virtualX, playerDx);
            if (leap || snake.xtra1 != entry.xtra1)
                Rastan_DcbWrite(dcb, &snake);
            /* Traditionalist/Pursuer runs the unmodified native policy. */
            if (actor->tactic != CEIMGS_WING_PURSUER)
            {
                c.allowAttack = enhanced_ground_attack;
                c.allowEarlyAttack = enhanced_ground_early_attack;
                c.attackUser = p;
            }
            p->enhancedRulesUsed = 1u;
        }
        const RastanSnakeScheduledResult result = Rastan_SnakeScheduledStep(dcb, &c);
        if (actor)
        {
            if (result != RAST_SNAKE_SCHEDULED_UPDATED)
                actor->valid = 0u;
            else if (enhanced)
            {
                const RastanDcbView after = Rastan_DcbRead(dcb);
                CeimGS_GroundWarriorAttackCompleted(actor, &entry, &after);
            }
        }
        ++p->outdoorSteps;
        return result != RAST_SNAKE_SCHEDULED_UNSUPPORTED;
    }
    if (type == 0x4Cu || type == 0x62u)
    {
        RastanDcbskelSchedulerContext c;
        RastanDcbskelScheduledResult r;
        memset(&c, 0, sizeof(c));
        c.terrainMemory = &p->terrain;
        c.playerX = livePlayer.x;
        c.playerY = livePlayer.y;
        c.rng = rng;
        c.rngUser = p;
        c.prepareCollisionInput = enemy_collision_input;
        c.collisionInputUser = p;
        c.consumeCollisionResult = consume_pest_collision;
        c.collisionResultUser = p;
        c.submitComposite = type == 0x62u ? skeleton_composite : goat_composite;
        c.compositeUser = p;
        c.submitShape = enemy_body;
        c.shapeUser = p;
        c.killed = actor_score;
        c.killedUser = p;
        /* DCBSKEL $F6EB/$FFAB both request the $7024 wave. */
        c.nonlethalHit = enemy_hurt; c.nonlethalUser = p;
        /* Both DCBSKEL owners publish their final local view before returning.
         * Retire offscreen after that write, never resurrect a free slot. */
        c.offscreen = NULL; c.offscreenUser = p;
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        CeimGSGroundWarriorActor *actor = enhanced_ground_actor(p, dcb, type);
        const bool enhanced = actor && p->gameplayMode == CEIMGS_GAMEPLAY_ENHANCED && !p->demoActive;
        if (enhanced)
        {
            RastanDcbView warrior = entry;
            RastanTerrainPrimitiveOpsContext t;
            t.memory = p->terrain;
            const RastanTerrainProbeOps ops = Rastan_TerrainPrimitiveProbeOps(&t);
            const uint32_t seed = p->enhancedSeed ^
                ((uint32_t)p->respawns*UINT32_C(0x27D4EB2D))^p->session->newGame.phaseIndex;
            const int16_t playerDx = p->scene.valid ?
                (int16_t)(p->scene.playerX - p->scene.previousPlayerX):0;
            if (type == RAST_DCBSKEL_GOAT_MAN_TYPE)
                CeimGS_GoatObserve(p->goatActors, seed, p->engine.frameCounter, dcb, warrior.timer);
            else
                CeimGS_SkeletonObserve(p->skeletonActors, seed, p->engine.frameCounter, dcb, warrior.timer);

            const bool leap = CeimGS_GroundWarriorTryRetreatJump(actor, &warrior, &livePlayer,
                p->camera.virtualX, &ops);
            if (!leap)
                CeimGS_GroundWarriorSteer(actor, &warrior, &livePlayer, p->camera.virtualX, playerDx);
            if (leap || warrior.xtra1 != entry.xtra1)
                Rastan_DcbWrite(dcb, &warrior);

            /* Goat Pursuer is the native reference, including native admission. */
            if (type != RAST_DCBSKEL_GOAT_MAN_TYPE || actor->tactic != CEIMGS_WING_PURSUER)
            {
                c.allowAttack = enhanced_ground_attack;
                c.allowEarlyAttack = enhanced_ground_early_attack;
                c.attackUser = p;
            }
            p->enhancedRulesUsed = 1u;
        }
        r = type == 0x62u ? Rastan_SkeletonScheduledStep(dcb, &c) : Rastan_GoatScheduledStep(dcb, &c);
        if (actor)
        {
            if (r != RAST_DCBSKEL_UPDATED)
                actor->valid = 0u;
            else if (enhanced)
            {
                const RastanDcbView after = Rastan_DcbRead(dcb);
                CeimGS_GroundWarriorAttackCompleted(actor, &entry, &after);
            }
        }
        if (r == RAST_DCBSKEL_OFFSCREEN)
            resident_offscreen_effect(p, dcb, selector);
        if (r == RAST_DCBSKEL_KILLED)
            enemy_death(dcb, p);
        ++p->outdoorSteps;
        return r != RAST_DCBSKEL_UNSUPPORTED;
    }
    if (type == 0x20u || type == 0x22u)
    {
        RastanManyArmedBugSchedulerContext c;
        RastanTerrainPrimitiveOpsContext t;
        RastanTerrainProbeOps ops;
        memset(&c, 0, sizeof(c));
        t.memory = p->terrain;
        ops = Rastan_TerrainPrimitiveProbeOps(&t);
        c.terrainOps = &ops;
        c.terrainMemory = &p->terrain;
        c.playerX = livePlayer.x;
        c.playerY = livePlayer.y;
        c.rng = rng;
        c.rngUser = p;
        c.fireSwordSnapshotState = &p->snapshot;
        c.collisionSharedState = &p->collision;
        c.viewEventServices = &p->viewEvents;
        c.consumeCollisionResult = consume_pest_collision;
        c.collisionResultUser = p;
        c.killed = actor_score;
        c.killedUser = p;
        c.submitShape = submit_shape;
        c.shapeUser = p;
        if (type == 0x22u)
            return Rastan_BugProjectileScheduledStep(dcb, &c) != RAST_BUG_PROJECTILE_UNSUPPORTED;
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        if (p->gameplayMode == CEIMGS_GAMEPLAY_ENHANCED && !p->demoActive &&
           dcb != 0u && dcb / 2u < CEIMGS_WING_ACTOR_SLOTS) {
            RastanDcbView bug = entry;
            CeimGSMantisActor *actor = &p->mantisActors[dcb / 2u];
            const uint32_t seed = p->enhancedSeed ^
                ((uint32_t)p->respawns*UINT32_C(0x27D4EB2D))^p->session->newGame.phaseIndex;
            const int16_t playerDx = p->scene.valid ?
                (int16_t)(p->scene.playerX - p->scene.previousPlayerX):0;
            CeimGS_MantisObserve(p->mantisActors, seed, p->engine.frameCounter, dcb, bug.timer);
            CeimGS_MantisSteer(actor, &bug, &livePlayer, p->camera.virtualX, playerDx, &ops);
            if (bug.xtra1 != entry.xtra1)
                Rastan_DcbWrite(dcb, &bug);
            c.chooseAttack = enhanced_mantis_attack;
            c.attackUser = p;
            p->enhancedRulesUsed = 1u;
        }
        {
            RastanManyArmedBugStepResult r = Rastan_ManyArmedBugScheduledStep(dcb, &c);
            if (dcb / 2u < CEIMGS_WING_ACTOR_SLOTS)
            {
                if (r != RAST_BUG_STEP_UPDATED)
                    p->mantisActors[dcb / 2u].valid = 0u;
                else if (p->gameplayMode == CEIMGS_GAMEPLAY_ENHANCED && !p->demoActive)
                {
                    const RastanDcbView after = Rastan_DcbRead(dcb);
                    CeimGS_MantisAttackCompleted(&p->mantisActors[dcb / 2u], &entry, &after);
                }
            }
            if (r == RAST_BUG_STEP_KILLED)
                enemy_death(dcb, p);
            else if (r == RAST_BUG_STEP_OFFSCREEN)
            {
                /* $B650 calls $39CB, not the terminal free owner. The
                 * same slot becomes the short $06 effect, with no score,
                 * drop roll or immediate population decrement. DP42 still
                 * holds the incoming selector for the first $75 draw. */
                resident_offscreen_effect(p, dcb, selector);
            }
            else if (r == RAST_BUG_STEP_UPDATED)
            {
                RastanDcbView v = Rastan_DcbRead(dcb);
                bug_draw(p, dcb, &v, c.bodyShape);
            }
            if (r != RAST_BUG_STEP_UNSUPPORTED)
            {
                ++p->outdoorSteps;
                return 1;
            }
        }
    }
    if (type == 0x26u || type == 0x28u)
    {
        RastanChimeraSchedulerContext c;
        RastanTerrainPrimitiveOpsContext t;
        RastanTerrainProbeOps ops;
        memset(&c, 0, sizeof(c));
        t.memory = p->terrain;
        ops = Rastan_TerrainPrimitiveProbeOps(&t);
        c.terrainOps = &ops;
        c.terrainMemory = &p->terrain;
        c.playerX = livePlayer.x;
        c.playerY = livePlayer.y;
        c.rng = rng;
        c.rngUser = p;
        c.fireSwordSnapshotState = &p->snapshot;
        c.collisionSharedState = &p->collision;
        c.viewEventServices = &p->viewEvents;
        c.consumeCollisionResult = consume_pest_collision;
        c.collisionResultUser = p;
        c.killed = actor_score;
        c.killedUser = p;
        c.submitShape = submit_shape;
        c.shapeUser = p;
        c.audioServices = p->session->audioServices;
        if (type == 0x28u)
            return Rastan_ChimeraFireballScheduledStep(dcb, &c) != RAST_CHIMERA_FIREBALL_UNSUPPORTED;
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        CeimGSKemmlerActor *actor = NULL;
        if (p->gameplayMode == CEIMGS_GAMEPLAY_ENHANCED && !p->demoActive &&
           dcb != 0u && dcb / 2u < CEIMGS_WING_ACTOR_SLOTS) {
            actor = &p->kemmlerActors[dcb / 2u];
            RastanDcbView kemmler = entry;
            const uint32_t seed = p->enhancedSeed ^
                ((uint32_t)p->respawns*UINT32_C(0x27D4EB2D))^p->session->newGame.phaseIndex;
            CeimGS_KemmlerObserve(p->kemmlerActors, seed, p->engine.frameCounter, dcb, entry.timer);
            CeimGS_KemmlerPrepare(actor, &kemmler, &livePlayer, p->camera.virtualX, &ops);
            if (kemmler.action1 != entry.action1 || kemmler.xtra1 != entry.xtra1)
                Rastan_DcbWrite(dcb, &kemmler);
            c.allowAttack = enhanced_kemmler_allow;
            c.attackUser = actor;
            c.fireballSpawned = enhanced_kemmler_fired;
            c.fireballSpawnedUser = actor;
            p->enhancedRulesUsed = 1u;
        }
        {
            RastanChimeraScheduledResult r = Rastan_ChimeraScheduledStep(dcb, &c);
            if (actor)
            {
                if (r != RAST_CHIMERA_SCHEDULED_UPDATED)
                    actor->valid = 0u;
                else
                {
                    const RastanDcbView after = Rastan_DcbRead(dcb);
                    CeimGS_KemmlerAfterStep(actor, &entry, &after);
                }
            }
            if (r == RAST_CHIMERA_SCHEDULED_KILLED)
                enemy_death(dcb, p);
            if (r == RAST_CHIMERA_SCHEDULED_OFFSCREEN)
                resident_offscreen_effect(p, dcb, selector);
            if (r != RAST_CHIMERA_SCHEDULED_UNSUPPORTED)
            {
                ++p->outdoorSteps;
                return 1;
            }
        }
    }
    if (type == RAST_LIGHTNING_TYPE)
    {
        RastanLightningSchedulerContext c;
        memset(&c, 0, sizeof(c));
        c.cameraX = p->camera.virtualX;
        c.rng = rng;
        c.rngUser = p;
        c.readWord24 = memory_read;
        c.readUser = p;
        c.writeWord24 = memory_write;
        c.writeUser = p;
        c.audioServices = p->session->audioServices;
        c.submitShape = submit_shape;
        c.shapeUser = p;
        return Rastan_LightningScheduledStep(dcb, &c) != RAST_LIGHTNING_SCHEDULED_UNSUPPORTED;
    }
    if (type == RAST_DCB_DRAGON_MASTER)
    {
        RastanDragonSchedulerContext *c = &p->dragonScheduler;
        RastanDcbView entry = Rastan_DcbRead(dcb);
        unsigned first[RAST_DRAW_QUEUE_COUNT];
        motion_queue_starts(p, first);
        entry.x = p->dragon.x;
        entry.y = p->dragon.y;
        entry.action1 = p->dragon.action1;
        c->dragon = &p->dragon;
        c->death = &p->dragonDeath;
        c->rngNext = rng;
        c->rngUser = p;
        c->render = dragon_draw;
        c->renderUser = p;
        c->collision = dragon_collision;
        c->collisionUser = p;
        c->startFireEffect = dragon_start_fire;
        c->startFireEffectUser = p;
        c->hitEffect = dragon_hit;
        c->hitEffectUser = p;
        c->score = award;
        c->scoreUser = p;
        RastanDragonScheduledResult r = Rastan_DragonMasterScheduledStep(dcb, selector, c);
        if (r.status == RAST_DRAGON_SCHEDULED_UPDATED && p->dragon.action1 != RAST_DRAGON_DEATH)
        {
            RastanDcbView v = Rastan_DcbRead(dcb);
            v.x = p->dragon.x;
            v.y = p->dragon.y;
            v.action1 = p->dragon.action1;
            record_body_ranges(p, dcb, &entry, &v, first, 1u, 3u, 0u, 0u);
        }
        if (r.status == RAST_DRAGON_SCHEDULED_UPDATED || r.status == RAST_DRAGON_SCHEDULED_KILLED)
        {
            ++p->bossSteps;
            return p->error == 0u;
        }
        fail(p, 23u, 0x02EC72u);
        return 0;
    }
    if (type == RAST_DCB_DRAGON_FIRE)
    {
        RastanDragonFireSchedulerContext c;
        memset(&c, 0, sizeof(c));
        c.dragon = &p->dragon;
        c.renderPiece = dragon_fire_draw;
        c.renderPieceUser = p;
        c.collision = dragon_fire_collision;
        c.collisionUser = p;
        c.frameTail = dragon_tail;
        c.frameTailUser = p;
        RastanDragonFireScheduledResult r = Rastan_DragonFireScheduledStep(dcb, selector, &c);
        if (r.status == RAST_DRAGON_FIRE_SCHEDULED_UPDATED || r.status == RAST_DRAGON_FIRE_SCHEDULED_FINISHED)
            return p->error == 0u;
        fail(p, 23u, 0x02F290u);
        return 0;
    }
    if (type == RAST_DCB_DRAGON_DEATH)
    {
        RastanDragonDeathSchedulerContext c;
        memset(&c, 0, sizeof(c));
        c.dragon = &p->dragon;
        c.death = &p->dragonDeath;
        c.rawDp44 = p->engine.frameCounter;
        c.rngNext = rng;
        c.rngUser = p;
        c.waveService = boss_wave;
        c.waveUser = p;
        c.draw = sym_draw;
        c.drawUser = p;
        c.frameTail = dragon_tail;
        c.frameTailUser = p;
        RastanDragonDeathScheduledResult r = Rastan_DragonDeathScheduledStep(dcb, selector, &c);
        if (r.status == RAST_DRAGON_DEATH_SCHEDULED_UPDATED || r.status == RAST_DRAGON_DEATH_SCHEDULED_EFFECT_SPAWNED || r.status == RAST_DRAGON_DEATH_SCHEDULED_FINISHED)
            return p->error == 0u;
        fail(p, 23u, 0x02F75Cu);
        return 0;
    }
    if (type == RAST_DCB_SYMPLEGADES)
    {
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        const RastanSymBoltState before = p->symBolts;
        unsigned first[RAST_DRAW_QUEUE_COUNT];
        motion_queue_starts(p, first);
        RastanSymplegadesSchedulerContext c;
        memset(&c, 0, sizeof(c));
        c.bolts = &p->symBolts;
        c.rngNext = rng;
        c.rngUser = p;
        c.frameCounter = p->engine.frameCounter;
        c.roamTerrain = sym_roam;
        c.roamTerrainUser = p;
        c.fallGround = sym_fall;
        c.fallGroundUser = p;
        c.collision = sym_collision;
        c.collisionUser = p;
        c.draw = sym_draw;
        c.drawUser = p;
        c.hitEffect = enemy_hurt;
        c.hitEffectUser = p;
        c.kill = slay_kill;
        c.killUser = p;
        /* DCB3 $F005 clears DP42 only on active-volley entry. */
        if (Rastan_DcbRead(dcb).xtra2 == 0u)
            p->actorDrawSelector = 0u;
        RastanSymScheduledResult r = Rastan_SymplegadesScheduledStep(dcb, selector, &c);
        if (r.status == RAST_SYM_SCHEDULED_UPDATED)
        {
            const RastanDcbView v = Rastan_DcbRead(dcb);
            record_body_ranges(p, dcb, &entry, &v, first, 2u, 6u, 0x0B16u, 0x0B18u);
            if (entry.xtra2 == 0u && v.xtra2 == 0u)
                for (unsigned i = 0u; i < RAST_SYMPLEGADES_BOLT_COUNT; ++i)
                {
                    const RastanSymBolt *a = &before.bolt[i], *b = &p->symBolts.bolt[i];
                    if (a->active && b->active)
                        record_private_shot(p, dcb, &entry, &v, a->x, a->y, b->x, b->y,
                            Rastan_SymplegadesBoltShape(p->engine.frameCounter), first[0], 16u + i, 6u, 12u);
                }
        }
        if (r.status == RAST_SYM_SCHEDULED_UPDATED || r.status == RAST_SYM_SCHEDULED_KILLED)
        {
            ++p->bossSteps;
            return 1;
        }
        fail(p, 23u, (uint32_t)r.status);
        return 0;
    }
    if (type == SLAY_DCB_TYPE)
    {
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        const RastanSlayOrbSystem before = p->slayOrbs;
        unsigned first[RAST_DRAW_QUEUE_COUNT];
        motion_queue_starts(p, first);
        RastanSlaySchedulerContext c;
        memset(&c, 0, sizeof(c));
        c.orbs = &p->slayOrbs;
        c.swoopTarget = &p->slayTarget;
        c.rng = rng;
        c.rngUser = p;
        c.ground = slay_ground;
        c.groundUser = p;
        c.collision = slay_collision;
        c.collisionUser = p;
        c.draw = slay_draw;
        c.drawUser = p;
        c.hitEffect = enemy_hurt;
        c.hitEffectUser = p;
        c.kill = slay_kill;
        c.killUser = p;
        /* DCB2 $F46B clears DP42 before any boss hit/death. */
        p->actorDrawSelector = 0u;
        RastanSlayScheduledResult r = Rastan_SlayScheduledStep(dcb, selector, &c);
        if (r.status == RAST_SLAY_SCHEDULED_UPDATED)
        {
            const RastanDcbView v = Rastan_DcbRead(dcb);
            record_body_ranges(p, dcb, &entry, &v, first, 4u, 18u, 0x0A19u, 0x0A1Bu);
            for (unsigned ch = 0u; ch < SLAY_ORB_CHANNELS; ++ch)
                if (before.timer[ch] != 1)
                    for (unsigned i = 0u; i < SLAY_ORBS_PER_CHANNEL; ++i)
                    {
                        const RastanSlayOrb *a = &before.orb[ch][i], *b = &p->slayOrbs.orb[ch][i];
                        if (a->active && b->active)
                            record_private_shot(p, dcb, &entry, &v, a->x, a->y, b->x, b->y,
                                (uint16_t)(0x0A19u + before.shapePhase % 3u), first[0],
                                16u + ch*SLAY_ORBS_PER_CHANNEL + i, 1u, 6u);
                    }
        }
        if (r.status == RAST_SLAY_SCHEDULED_UPDATED || r.status == RAST_SLAY_SCHEDULED_KILLED)
        {
            ++p->bossSteps;
            return 1;
        }
        fail(p, 23u, (uint32_t)r.status);
        return 0;
    }
    if (type == 0x54u)
    {
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        const RastanGratonKnifeSystem before = p->gratonKnives;
        unsigned first[RAST_DRAW_QUEUE_COUNT];
        motion_queue_starts(p, first);
        RastanGratonSchedulerContext c;
        RastanTerrainPrimitiveOpsContext t;
        RastanTerrainProbeOps ops;
        RastanGratonScheduledResult r;
        memset(&c, 0, sizeof(c));
        t.memory = p->terrain;
        ops = Rastan_TerrainPrimitiveProbeOps(&t);
        c.knives = &p->gratonKnives;
        c.terrainOps = &ops;
        c.queues = &p->queues;
        c.groupBase128 = p->session->resources->shapeTables.groupBase;
        c.virtualX = p->camera.virtualX;
        c.virtualY = p->camera.virtualY;
        c.rawDp6E = (int16_t)p->camera.virtualX;
        c.rawDp70 = (int16_t)p->camera.virtualY;
        c.rawScreenOffset2A31 = p->pipeline.scrollOffset;
        c.rng = rng;
        c.rngUser = p;
        c.prepareCollisionInput = enemy_collision_input;
        c.collisionInputUser = p;
        c.consumeCollisionResult = consume_pest_collision;
        c.collisionResultUser = p;
        c.scoreState = &p->score;
        c.necklaceActive = (int16_t)p->engine.timer45E9 >= 0;
        c.waveService = boss_wave;
        c.waveUser = p;
        c.scorePublished = publish_award;
        c.scorePublishedUser = p;
        r = Rastan_GratonScheduledStep(dcb, selector, &c);
        if (r.status == RAST_GRATON_SCHEDULED_UPDATED)
        {
            const RastanDcbView v = Rastan_DcbRead(dcb);
            record_body_ranges(p, dcb, &entry, &v, first, 4u, 15u, 0x0917u, 0x0919u);
            if (before.countdown == 0 && p->gratonKnives.countdown == 0)
                for (unsigned i = 0u; i < GRATON_KNIFE_COUNT; ++i)
                {
                    const RastanGratonKnife *a = &before.knife[i], *b = &p->gratonKnives.knife[i];
                    if (a->active && b->active)
                        record_private_shot(p, dcb, &entry, &v, a->x, a->y, b->x, b->y,
                            Rastan_GratonKnifeShapeForSlot(&before, c.rawDp6E, (uint16_t)i),
                            first[0], 16u + i, 8u, 8u);
                }
        }
        if (r.status == RAST_GRATON_SCHEDULED_UPDATED || r.status == RAST_GRATON_SCHEDULED_KILLED)
        {
            p->engine.reserveLives = (uint16_t)p->score.reserveLives;
            ++p->bossSteps;
            return 1;
        }
        fail(p, 23u, (uint32_t)r.status);
        return 0;
    }
    if (type == 0x56u)
    {
        RastanDcbView v = Rastan_DcbRead(dcb);
        uint16_t phase = p->session->newGame.phaseIndex;
        uint16_t loadedPhase = phase;
        int16_t aux = (int16_t)p->session->newGame.phaseAuxState;
        RastanPostBossAdvance r = Rastan_PostBossDelayAdvance(&v, &phase, &aux);
        Rastan_DcbWrite(dcb, &v);
        /* Released $03:452D advances phase and marks $2A2F negative after
         * all 60 ticks. The next frame presents $230B before rebuilding 2A. */
        if (r.expired)
        {
            if (loadedPhase == 2u || loadedPhase == 5u || loadedPhase == 8u || loadedPhase == 11u)
            {
                p->session->newGame.phaseIndex = phase;
                p->session->newGame.phaseAuxState = (uint16_t)aux;
                p->roundIntroPending = 1;
            }
            else
                fail(p, 20u, 0x021F1Cu);
        }
        return 1;
    }
    if (type == RAST_RANDOM_ITEM_TYPE)
    {
        RastanItemEffectState state = {livePlayer.action1, livePlayer.step1, livePlayer.life,
            memory_read(0x0245E3u, p), memory_read(0x0245E5u, p), (uint16_t)p->player.ringState45E7,
            p->engine.timer45E9, p->engine.timer45EB};
        RastanItemSchedulerContext c;
        RastanItemScheduledResult r;
        memset(&c, 0, sizeof(c));
        c.state = &state;
        c.currentScore = p->score.score;
        c.prepareCollisionInput = prepare_collision;
        c.collisionInputUser = p;
        c.consumeCollisionResult = consume_pickup_collision;
        c.collisionResultUser = p;
        c.submitShape = pickup_shape;
        c.shapeUser = p;
        c.callResidentHelper = item_helper;
        c.helperUser = p;
        c.awardScore = item_score;
        c.scoreUser = p;
        c.audioServices = p->session->audioServices;
        c.publishEffect = item_publish;
        c.publishEffectUser = p;
        r = Rastan_ItemScheduledStep(dcb, &c);
        if (r != RAST_ITEM_SCHEDULED_UNSUPPORTED)
            return 1;
    }
    if (type == 0x2Au)
    {
        RastanDcbbSchedulerContext c;
        memset(&c, 0, sizeof(c));
        c.terrainMemory = &p->terrain;
        c.playerX = livePlayer.x;
        c.playerY = livePlayer.y;
        c.rng = rng;
        c.rngUser = p;
        c.fireSwordSnapshotState = &p->snapshot;
        c.collisionSharedState = &p->collision;
        c.consumeCollisionResult = consume_pest_collision;
        c.collisionResultUser = p;
        c.submitBodyShape = enemy_body;
        c.bodyUser = p;
        c.submitWeapon = fighter_weapon;
        c.weaponUser = p;
        c.nonlethalHit = fighter_hurt;
        c.nonlethalUser = p;
        c.killed = actor_score;
        c.killedUser = p;
        {
            RastanDcbbScheduledResult r = Rastan_DcbbScheduledStep(dcb, &c);
            if (r == RAST_DCBB_SCHEDULED_KILLED)
                enemy_death(dcb, p);
            if (r == RAST_DCBB_SCHEDULED_OFFSCREEN)
                resident_offscreen_effect(p, dcb, selector);
            if (r != RAST_DCBB_SCHEDULED_UNSUPPORTED)
            {
                ++p->fighterSteps;
                return 1;
            }
        }
    }
    if (type == 0x2Cu || type == 0x3Eu)
    {
        RastanMedusaSchedulerContext c;
        RastanTerrainPrimitiveOpsContext t;
        RastanTerrainProbeOps ops;
        memset(&c, 0, sizeof(c));
        t.memory = p->terrain;
        ops = Rastan_TerrainPrimitiveProbeOps(&t);
        c.terrainMemory = &p->terrain;
        c.terrainOps = &ops;
        c.playerX = livePlayer.x;
        c.playerY = livePlayer.y;
        c.rng = rng;
        c.rngUser = p;
        c.fireSwordSnapshotState = &p->snapshot;
        c.collisionSharedState = &p->collision;
        c.prepareCollisionInput = enemy_collision_input;
        c.collisionInputUser = p;
        c.viewEventServices = &p->viewEvents;
        c.consumeCollisionResult = consume_pest_collision;
        c.collisionResultUser = p;
        c.submitComposite = medusa_composite;
        c.compositeUser = p;
        c.submitShape = submit_shape;
        c.shapeUser = p;
        c.nonlethalHit = enemy_hurt;
        c.nonlethalUser = p;
        c.killed = actor_score;
        c.killedUser = p;
        if (type == 0x2Cu)
        {
            RastanMedusaScheduledResult r = Rastan_MedusaScheduledStep(dcb, &c);
            if (r == RAST_MEDUSA_SCHEDULED_KILLED)
                enemy_death(dcb, p);
            if (r == RAST_MEDUSA_SCHEDULED_OFFSCREEN)
                resident_offscreen_effect(p, dcb, selector);
            if (r != RAST_MEDUSA_SCHEDULED_UNSUPPORTED)
            {
                ++p->medusaSteps;
                return 1;
            }
        }
        if (type == 0x3Eu && Rastan_MedusaGasScheduledStep(dcb, &c) != RAST_MEDUSA_GAS_UNSUPPORTED)
            return 1;
    }
    if (type == 0x60u)
    {
        RastanCloudSchedulerContext c;
        memset(&c, 0, sizeof(c));
        c.scrollX = (int16_t)p->camera.virtualX;
        c.scrollY = (int16_t)p->camera.virtualY;
        c.rng = rng;
        c.rngUser = p;
        c.prepareCollisionInput = prepare_collision;
        c.collisionInputUser = p;
        c.consumeCollisionResult = cloud_collision;
        c.collisionResultUser = p;
        c.submitDraw = cloud_draw;
        c.drawUser = p;
        c.audioServices = p->session->audioServices;
        return Rastan_CloudScheduledStep(dcb, &c) != RAST_CLOUD_SCHEDULED_UNSUPPORTED;
    }
    if (type == RAST_SPEAR_R2_LEFT_TYPE || type == RAST_SPEAR_R2_RIGHT_TYPE || type == RAST_SPEAR_R3_LEFT_TYPE)
    {
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        RastanDcbView v = entry;
        const unsigned q = Rastan_DrawSelectorForPriority(entry.priority) / 2u;
        const unsigned first = q < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[q] / 2u : 0u;
        RastanExtensionFrame f = Rastan_SpearAdvance(&v);
        RastanSpearRenderInfo r = Rastan_SpearRenderInfoFor(
            type == RAST_SPEAR_R2_LEFT_TYPE ? RAST_SPEAR_R2_LEFT :
            type == RAST_SPEAR_R3_LEFT_TYPE ? RAST_SPEAR_R3_LEFT : RAST_SPEAR_R2_RIGHT, f.extension);
        int16_t extent = (int16_t)(f.extension + (r.extendsRight ? 16u : 8u));
        RastanCollisionBodyRecord body = {(uint16_t)v.x, (uint16_t)v.y,
            r.extendsRight ? 16 : (int16_t)-extent, r.extendsRight ? extent : 0, 0, 32, 0, (uint16_t)(type == RAST_SPEAR_R3_LEFT_TYPE ? 4u : 8u)};
        /* Released $6D76-$6E13 / $6E85-$6F1A: paired tip/shaft rows
         * Y+4/Y+20, 8-byte shaft stride, foreground base, original $3FC1
         * rectangle (field +$0C zero). No fabricated direct damage. */
        submit_shape(dcb, r.tipShape, (int16_t)(v.x + (r.extendsRight ? extent : (8 - extent))), (int16_t)(v.y + 20), p);
        submit_shape(dcb, r.tipShape, (int16_t)(v.x + (r.extendsRight ? extent : (8 - extent))), (int16_t)(v.y + 4), p);
        while ((extent = (int16_t)(extent - 8)) > 0)
        {
            int16_t x = (int16_t)(v.x + (r.extendsRight ? extent : -extent));
            submit_shape(dcb, r.shaftShape, x, (int16_t)(v.y + 20), p);
            submit_shape(dcb, r.shaftShape, x, (int16_t)(v.y + 4), p);
        }
        const unsigned end = q < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[q] / 2u : 0u;
        submit_shape_queue(dcb, r.baseShape, v.x, v.y, 4u, p);
        (void)mechanism_collision(p, dcb, &v, &body);
        Rastan_DcbWrite(dcb, &v);
        record_motion_range(p, dcb, &entry, &v,
            (int16_t)(v.x + (r.extendsRight ? (int)f.extension : -(int)f.extension)), v.y,
            q, first, end, CEIMGS_POSE_SEGMENT, 1u, entry.xtra1, 0u);
        return 1;
    }
    if (type == RAST_UPWARD_SEGMENTED_TYPE)
    {
        RastanDcbView v = Rastan_DcbRead(dcb);
        RastanUpwardSegmentedFrame f = Rastan_UpwardSegmentedAdvance(&v);
        int16_t remaining = (int16_t)f.extension;
        CeimGSColumnSample *sample = NULL;
        if (p->pendingColumnCount < 60u)
        {
            sample = &p->pendingColumns[p->pendingColumnCount++];
            memset(sample, 0, sizeof(*sample));
            sample->dcb = dcb;
            sample->x = (uint16_t)v.x;
            sample->y = (uint16_t)v.y;
            sample->shape = v.xtra4;
            sample->timer = v.timer;
            sample->extension = f.extension;
            for (unsigned q = 0u; q < RAST_DRAW_QUEUE_COUNT; ++q)
                sample->first[q] = p->queues.countBytes[q] / 2u;
        }
        /* Released $7B4B..$7BD5: tip at Y+1-extent, shaft every16,
         * foreground base shape+4. $7B4E publishes the phase-specific
         * primary contact damage into $7BE7 before $3FC1. */
        submit_shape(dcb, v.xtra4, v.x, (int16_t)(v.y + 1 - remaining), p);
        uint16_t shape = v.xtra4;
        while ((remaining = (int16_t)(remaining - 16)) > 0)
        {
            ++shape;
            submit_shape(dcb, shape, v.x, (int16_t)(v.y - remaining), p);
        }
        if (sample)
            for (unsigned q = 0u; q < RAST_DRAW_QUEUE_COUNT; ++q)
                sample->end[q] = p->queues.countBytes[q] / 2u;
        submit_shape_queue(dcb, (uint16_t)(v.xtra4 + 4u), v.x, v.y, 4u, p);
        if (f.collisionActive)
        {
            RastanCollisionBodyRecord body = {(uint16_t)v.x, (uint16_t)v.y, -3, 12, (int16_t)(0u - f.extension), 0, 0, f.contactDamage};
            (void)mechanism_collision(p, dcb, &v, &body);
        }
        Rastan_DcbWrite(dcb, &v);
        return 1;
    }
    if (type == 0x34u)
    {
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        RastanDcbView v = entry;
        RastanExtensionFrame f = Rastan_DownwardSegmentedAdvance(&v);
        const unsigned q = Rastan_DrawSelectorForPriority(entry.priority) / 2u;
        const unsigned first = q < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[q] / 2u : 0u;
        RastanCollisionBodyRecord body = {(uint16_t)v.x, (uint16_t)v.y, -8, 8, 0, (int16_t)(f.extension + 32u), 0, (uint16_t)(f.action1 == 2u ? 12u : 48u)};
        int16_t remaining = (int16_t)f.extension;
        /* Released $6C79-$6CF4: moving tip, descending shaft copies,
         * foreground base at X-1,Y-18, then original damage rectangle. */
        submit_shape(dcb, (uint16_t)(v.xtra4 + 2u), v.x, (int16_t)(v.y + remaining), p);
        do {
            remaining = (int16_t)(remaining - 16);
            submit_shape(dcb, (uint16_t)(v.xtra4 + 1u), v.x, (int16_t)(v.y + remaining), p);
        } while (remaining >= 0);
        const unsigned end = q < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[q] / 2u : 0u;
        submit_shape_queue(dcb, v.xtra4, (int16_t)(v.x - 1), (int16_t)(v.y - 18), 4u, p);
        (void)mechanism_collision(p, dcb, &v, &body);
        Rastan_DcbWrite(dcb, &v);
        record_motion_range(p, dcb, &entry, &v, v.x, (int16_t)(v.y + f.extension),
            q, first, end, CEIMGS_POSE_SEGMENT, 1u, 0u, entry.xtra1);
        return 1;
    }
    if (type == RAST_SLIDING_WALL_TYPE)
    {
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        RastanDcbView v = entry;
        RastanSlidingWallPose f = Rastan_SlidingWallAdvance(&v);
        const unsigned q = Rastan_DrawSelectorForPriority(entry.priority) / 2u;
        const unsigned first = q < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[q] / 2u : 0u;
        RastanCollisionBodyRecord body = {(uint16_t)f.collisionX, (uint16_t)f.collisionY, 0, 8, 0, 128, 0, 0};
        uint16_t hit;
        /* Released $6B58-$6BAE: six tiles down, primary overlap pushes right. */
        for (unsigned i = 0; i < f.copies; ++i)
            submit_shape(dcb, f.shape, f.drawX, (int16_t)(f.drawY + i*f.spacing), p);
        hit = mechanism_collision(p, dcb, &v, &body);
        if (hit & RAST_COLLISION_BODY_OVERLAP)
            p->player.rawA0 = (int16_t)((uint16_t)p->player.rawA0 + (uint16_t)f.collisionX + 14u - p->player.posX);
        Rastan_DcbWrite(dcb, &v);
        if (q < RAST_DRAW_QUEUE_COUNT)
            record_motion_range(p, dcb, &entry, &v, f.drawX, f.drawY, q, first,
                p->queues.countBytes[q] / 2u, CEIMGS_POSE_ANCHOR, 1u, 1u, 0u);
        ++p->wallSteps;
        return 1;
    }
    if (type == RAST_CYCLIC_TILED_BARRIER_TYPE)
    {
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        RastanDcbView v = entry;
        const unsigned q = Rastan_DrawSelectorForPriority(entry.priority) / 2u;
        const unsigned first = q < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[q] / 2u : 0u;
        RastanCyclicBarrierFrame f = Rastan_CyclicBarrierAdvance(&v);
        uint16_t remaining = f.renderExtent;
        int16_t y = (int16_t)(v.y + (remaining & 15u)-16u);
        RastanCollisionBodyRecord body = {(uint16_t)v.x, (uint16_t)v.y, 0, 8, 0, (int16_t)f.renderExtent, 0, 0};
        uint16_t hit;
        /* Released $6988-$6A3F: tiled shaft, moving cap, foreground base,
         * then $3FC1 and the exact primary-overlap displacement correction. */
        for (;;)
        {
            submit_shape(dcb, (uint16_t)(v.xtra1 + 1u), v.x, y, p);
            if (remaining < 16u)
                break;
            remaining = (uint16_t)(remaining - 16u);
            y = (int16_t)(y + 16);
        }
        submit_shape(dcb, (uint16_t)(v.xtra1 + 2u), v.x, (int16_t)(v.y + f.renderExtent), p);
        const unsigned end = q < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[q] / 2u : 0u;
        submit_shape_queue(dcb, v.xtra1, v.x, (int16_t)(v.y - 16), 4u, p);
        hit = mechanism_collision(p, dcb, &v, &body);
        if (hit & RAST_COLLISION_BODY_OVERLAP)
        {
            if ((uint16_t)(v.x + 3) < p->player.posX)
                p->player.rawA0 = (int16_t)((uint16_t)p->player.rawA0 + (uint16_t)v.x + 12u - p->player.posX);
            else
                p->player.rawA0 = (int16_t)((uint16_t)p->player.rawA0 - (p->player.posX - (uint16_t)v.x)-4u);
        }
        Rastan_DcbWrite(dcb, &v);
        if (f.eventTriggered)
            sampled_sound(f.eventValue, 0xFFFFu, 0xFF04u, p);
        record_motion_range(p, dcb, &entry, &v, v.x, (int16_t)(v.y + f.renderExtent),
            q, first, end, CEIMGS_POSE_SEGMENT, 1u, 0u, 4u);
        return 1;
    }
    if (type == RAST_SEGMENTED_FIRE_VISUAL_TYPE)
    {
        RastanDcbView v = Rastan_DcbRead(dcb);
        RastanDrawPose poses[64];
        size_t i, n;
        n = Rastan_SegmentedFireAdvance(&v, poses, 64u);
        for (i = 0; i < n; ++i)
            submit_shape(dcb, poses[i].shape, poses[i].x, poses[i].y, p);
        Rastan_DcbWrite(dcb, &v);
        return 1;
    }
    if (type == 0x44u || type == 0x46u)
    {
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        RastanDcbView v = entry;
        const unsigned q = Rastan_DrawSelectorForPriority(entry.priority) / 2u;
        unsigned first = q < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[q] / 2u : 0u;
        uint16_t old = (uint16_t)(v.step1 >> 8u);
        RastanStageMotionPose f = type == 0x44u ? Rastan_FloatingRockAdvance(&v) : Rastan_OscillatingBoulderAdvance(&v);
        uint16_t post = (uint16_t)(v.step1 >> 8u);
        if (type == 0x44u)
        {
            submit_shape(dcb, f.shape, f.x, f.y, p);
            submit_shape(dcb, f.shape, (int16_t)(f.x + 16), f.y, p);
        }
        else if (f.collisionActive)
            submit_shape(dcb, (uint16_t)(f.shape + 1u), f.x, v.y, p);
        if (f.collisionActive)
        {
            uint16_t hit;
            /* Released dynamic bodies at $7298/$7396, Y=$8212 disabled secondary. */
            RastanCollisionBodyRecord body = {(uint16_t)f.x, (uint16_t)f.y, 0,
                type == 0x44u ? 31 : 15, type == 0x44u ? -15 : -4, type == 0x44u ? 7 : 0, 0, 0};
            hit = mechanism_collision(p, dcb, &v, &body);
            if (hit & RAST_COLLISION_BODY_OVERLAP)
            {
                RastanPlayerContactMailbox contact = {(uint16_t)p->player.rawA0, (uint16_t)p->player.rawA2,
                    (uint16_t)p->player.rawA4, (uint16_t)p->player.rawA6};
                if (type == 0x44u)
                    Rastan_PlayerContactFromFloatingRock(&contact, (uint16_t)v.y, old, post);
                else
                {
                    Rastan_PlayerContactFromOscillatingRock(&contact, (uint16_t)v.y, post);
                    if (v.xtra1 == 0u)
                        v.xtra1 = v.xtra4;
                }
                p->player.rawA0 = (int16_t)contact.deltaX;
                p->player.rawA4 = (int16_t)contact.supportFlag;
                p->player.rawA6 = (int16_t)contact.supportY;
            }
        }
        /* Released $731A BEQ skips both draws while displacement is zero.
         * The boulder's earlier base draw stays fixed. */
        if (type == 0x46u && f.collisionActive)
        {
            first = q < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[q] / 2u : 0u;
            submit_shape(dcb, f.shape, f.x, f.y, p);
        }
        Rastan_DcbWrite(dcb, &v);
        if ((type == 0x44u || f.collisionActive) && q < RAST_DRAW_QUEUE_COUNT)
            record_motion_range(p, dcb, &entry, &v, f.x, f.y, q, first,
                p->queues.countBytes[q] / 2u, CEIMGS_POSE_ANCHOR, 1u,
                type == 0x44u ? 2u : 0u, type == 0x46u ? 2u : 0u);
        return 1;
    }
    if (type == 0x42u)
    {
        RastanDcbView water = Rastan_DcbRead(dcb);
        RastanShapeId shape = Rastan_MuddyWaterAdvance(&water);
        Rastan_DcbWrite(dcb, &water);
        submit_shape(dcb, shape, water.x, water.y, p);
        return 1;
    }
    if (type == RAST_TORCH_PAIR_TYPE)
    {
        RastanDcbView v = Rastan_DcbRead(dcb);
        RastanTorchPairFrame f = Rastan_TorchPairAdvance(&v);
        submit_shape(dcb, f.shape, f.x1, f.y, p);
        submit_shape(dcb, f.shape, f.x2, f.y, p);
        Rastan_DcbWrite(dcb, &v);
        return 1;
    }
    if (type == RAST_BOBBING_PLATFORM_TYPE)
    {
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        RastanDcbView v = entry;
        const unsigned q = Rastan_DrawSelectorForPriority(entry.priority) / 2u;
        const unsigned first = q < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[q] / 2u : 0u;
        RastanBobbingPlatformFrame f = Rastan_BobbingPlatformAdvance(&v);
        uint16_t extent = f.displacement;
        uint16_t shape = f.shapeA;
        /* Retail $683D..$68C9: right then left, 16-pixel segment
         * stride; the fixed base explicitly selects DP42=4. */
        for (;;)
        {
            int16_t x = (int16_t)((uint16_t)v.x + v.step2), y = (int16_t)((uint16_t)v.y - extent);
            submit_shape(dcb, shape, (int16_t)(x + 8), y, p);
            submit_shape(dcb, shape, x, y, p);
            if (extent <= 16u)
                break;
            extent = (uint16_t)(extent - 16u);
            shape = f.shapeB;
        }
        const unsigned end = q < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[q] / 2u : 0u;
        submit_shape_queue(dcb, f.shapeC, (int16_t)(v.x - 3), v.y, 4u, p);
        if (f.collisionActive)
        {
            RastanCollisionBodyRecord body = {(uint16_t)v.x, (uint16_t)v.y, -3, 12,
                (int16_t)(0u - f.displacement), 0, 0, f.renderSpan};
            (void)mechanism_collision(p, dcb, &v, &body);
        }
        Rastan_DcbWrite(dcb, &v);
        record_motion_range(p, dcb, &entry, &v, (int16_t)(v.x + v.step2),
            (int16_t)(v.y - f.displacement), q, first, end,
            CEIMGS_POSE_SEGMENT, 1u, 0u, entry.xtra1);
        return 1;
    }
    if (type == RAST_EXIT_R1A_TYPE || type == RAST_EXIT_R1C_TYPE || type == RAST_EXIT_R2A_TYPE || type == RAST_EXIT_R2C_TYPE || type == RAST_EXIT_R3A_TYPE || type == RAST_EXIT_R3C_TYPE || type == RAST_EXIT_R4A_TYPE || type == RAST_EXIT_R4B_TYPE)
    {
        size_t n, i;
        const RastanFixedShapePlacement *list = Rastan_ExitSetpiecePlacements(type, &n);
        for (i = 0u; i < n; ++i)
            submit_shape(dcb, list[i].shape, (int16_t)list[i].x, (int16_t)list[i].y, p);
        ++p->fortressSteps;
        return 1;
    }
    if (type == 0x4Eu || type == 0x50u)
    {
        RastanPursuitFlyerSchedulerContext context;
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        const unsigned queue = selector / 2u;
        const unsigned first = queue < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[queue] / 2u : 0u;
        memset(&context, 0, sizeof(context));
        context.playerX = livePlayer.x;
        context.playerY = livePlayer.y;
        context.rng = rng;
        context.rngUser = p;
        if (p->gameplayMode == CEIMGS_GAMEPLAY_ENHANCED &&
           !p->demoActive && dcb != 0u && dcb / 2u < CEIMGS_WING_ACTOR_SLOTS) {
            RastanDcbView flyer = Rastan_DcbRead(dcb);
            CeimGSWingedManActor *actor = type == RAST_BAT_TYPE ?
                &p->harpieActors[dcb / 2u]:&p->wingedActors[dcb / 2u];
            const uint32_t seed = p->enhancedSeed ^
                ((uint32_t)p->respawns*UINT32_C(0x27D4EB2D))^p->session->newGame.phaseIndex;
            const int16_t playerDx = p->scene.valid ?
                (int16_t)(p->scene.playerX - p->scene.previousPlayerX):0;
            if (type == RAST_BAT_TYPE)
                CeimGS_HarpieObserve(p->harpieActors, seed, p->engine.frameCounter, dcb, flyer.timer);
            else
                CeimGS_WingedManObserve(p->wingedActors, seed, p->engine.frameCounter, dcb, flyer.timer);
            p->enhancedRulesUsed = 1u;
            /* Only motion reads the alternate Y; live collision and attack
             * admission read slot zero, never the steering target. */
            context.playerY = CeimGS_WingedManSteer(actor, &flyer, &livePlayer,
                p->camera.virtualX, p->camera.virtualY, playerDx);
            context.allowAttack = enhanced_pursuit_attack;
            context.attackUser = p;
            Rastan_DcbWrite(dcb, &flyer);
        }
        context.prepareCollisionInput = prepare_collision;
        context.collisionInputUser = p;
        context.consumeCollisionResult = pursuit_collision;
        context.collisionResultUser = p;
        context.submitRender = pursuit_render;
        context.renderUser = p;
        context.awardScore = actor_score;
        context.scoreUser = p;
        context.destroy = pursuit_destroy;
        context.destroyUser = p;
        const RastanPursuitScheduledResult result = Rastan_PursuitFlyerScheduledStep(dcb, type == 0x4Eu ?
            RAST_PURSUIT_FLYER_WINGED_MAN:RAST_PURSUIT_FLYER_BAT, &context);
        if (result == RAST_PURSUIT_SCHEDULED_UNSUPPORTED)
            return 0;
        /* $C02D composes the large bat from native post-motion lists.
         * Record the entire successful dispatch, excluding lethal tails. */
        if (type == RAST_BAT_TYPE && result == RAST_PURSUIT_SCHEDULED_UPDATED)
        {
            const RastanDcbView v = Rastan_DcbRead(dcb);
            if (v.type == RAST_BAT_TYPE)
                record_actor_pose(p, dcb, &v, queue, first, &entry);
        }
        ++p->pursuitSteps;
        return 1;
    }
    if (type == 0x5Eu)
    {
        RastanPestSchedulerContext context;
        const RastanDcbView entry = Rastan_DcbRead(dcb);
        const unsigned queue = Rastan_DrawSelectorForPriority(entry.priority) / 2u;
        const unsigned first = queue < RAST_DRAW_QUEUE_COUNT ? p->queues.countBytes[queue] / 2u : 0u;
        memset(&context, 0, sizeof(context));
        context.playerX = livePlayer.x;
        context.playerY = livePlayer.y;
        context.viewEventServices = &p->viewEvents;
        context.rng = rng;
        context.rngUser = p;
        context.rawDpBA = pest_tier;
        context.rawDpBAUser = p;
        context.collisionSharedState = &p->collision;
        context.fireSwordSnapshotState = &p->snapshot;
        context.consumeCollisionResult = consume_pest_collision;
        context.collisionResultUser = p;
        context.submitShape = submit_shape;
        context.shapeUser = p;
        context.score = actor_score;
        context.scoreUser = p;
        const RastanPestScheduledResult result = Rastan_PestScheduledStep(dcb, &context);
        if (result == RAST_PEST_SCHEDULED_UNSUPPORTED)
            return 0;
        /* Native $C54B draws before collision; the impact tail can append
         * another shape. Capture only UPDATED native pest variants. */
        if (result == RAST_PEST_SCHEDULED_UPDATED &&
           (entry.xtra3 == 0u || entry.xtra3 == 8u || entry.xtra3 == 0x10u ||
            entry.xtra3 == 0x18u || entry.xtra3 == 0x1Au)) {
            const RastanDcbView v = Rastan_DcbRead(dcb);
            const uint16_t variant = entry.xtra3 == 0x1Au ? 0x18u : entry.xtra3;
            if (v.type == RAST_FLYING_PEST_TYPE && v.xtra3 == variant &&
               queue < RAST_DRAW_QUEUE_COUNT &&
               p->queues.countBytes[queue] / 2u == first + 1u)
                record_actor_pose(p, dcb, &v, queue, first, &entry);
        }
        ++p->pestSteps;
        return 1;
    }
    if (type == 0x12u || type == 0x14u || type == 0x3Cu || type == 0x68u || type == 0x76u || type == 0x78u)
    {
        RastanScheduledCollisionContext context;
        memset(&context, 0, sizeof(context));
        context.rng = rng;
        context.rngUser = p;
        context.fireSwordSnapshotState = &p->snapshot;
        context.collisionSharedState = &p->collision;
        context.viewEventServices = &p->viewEvents;
        context.consumeCollisionResult = consume_hazard_collision;
        context.collisionResultUser = p;
        context.submitShape = hazard_shape;
        context.shapeUser = p;
        /* The scheduler's draw callback has no DCB argument; retain the
         * DODCBS-published priority selector separately from scroll offset. */
        p->actorDrawSelector = selector;
        if (Rastan_ScheduledHazardStep(dcb, &context) == RAST_SCHEDULED_UNSUPPORTED)
            return 0;
        ++p->rockSteps;
        return 1;
    }
    if (type == 0x10u)
    {
        RastanFireSwordSchedulerContext context;
        memset(&context, 0, sizeof(context));
        context.terrain = p->terrain;
        context.submitShape = pickup_shape;
        context.shapeUser = p;
        if (Rastan_FireSwordScheduledStep(dcb, &context) == RAST_FIRE_SWORD_SCHEDULED_UNSUPPORTED)
            return 0;
        ++p->projectileSteps;
        return 1;
    }
    if (type == 0x04u || type == 0x06u || type == 0x08u)
    {
        RastanDcbView v = Rastan_DcbRead(dcb);
        RastanCombatEffectFrame frame = Rastan_CombatEffectAdvance(&v);
        if (frame.draw)
        {
            submit_shape(dcb, frame.shape, v.x, v.y, p);
            ++p->effectsDrawn;
        }
        if (frame.freeNow)
        {
            /* Released $396B/$3CD9/$41E6: negative TYPE, then DEC $6C. */
            Rastan_DcbFree(dcb); Rastan_DcbRawCounter6CDecrement();
        }
        else
            Rastan_DcbWrite(dcb, &v);
        return 1;
    }
    if (type == 0x24u)
    {
        RastanDcbView v = Rastan_DcbRead(dcb);
        RastanImpactFrame frame = Rastan_ImpactAdvance(&v);
        if (frame.firstFrameSetup)
            (void)Rastan_DcbViewEventEmitImpact(dcb, &v, &p->viewEvents);
        if (frame.draw)
        {
            submit_shape(dcb, frame.shape, v.x, v.y, p);
            ++p->effectsDrawn;
        }
        Rastan_DcbWrite(dcb, &v);
        if (frame.freeNow)
            Rastan_DcbRawCounter6CDecrement();
        return 1;
    }
    return 0;
}

static void dispatch_body(RastanDcbIndex dcb, RastanDcbType type, uint16_t selector, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    p->slot0.virtualX = p->camera.virtualX;
    p->slot0.virtualY = p->camera.virtualY;
    p->slot0.rawScreenOffset2A31 = p->pipeline.scrollOffset;
    if (type == 0u && dcb == 0u)
    {
        for (unsigned q = 0u; q < RAST_DRAW_QUEUE_COUNT; ++q)
            p->scene.playerFirst[q] = p->queues.countBytes[q] / 2u;
        RastanPlayerSlot0Result r = Rastan_PlayerSlot0ScheduledStep(dcb, selector, &p->slot0);
        for (unsigned q = 0u; q < RAST_DRAW_QUEUE_COUNT; ++q)
            p->scene.playerEnd[q] = p->queues.countBytes[q] / 2u;
        if (r.status != RAST_PLAYER_SLOT0_EXECUTED)
            fail(p, 6u, 0x029586u);
        return;
    }
    if (type == 0x82u)
    {
        /* $02:453F: submit before movement, accelerate by $0040 in
         * 8.8 fixed point, retire only on unsigned Y subtraction borrow. */
        RastanDcbView v = Rastan_DcbRead(dcb);
        uint16_t y = (uint16_t)v.y, dy;
        submit_shape(dcb, 0x98u, v.x, v.y, p);
        v.step1 = (uint16_t)(v.step1 + 0x40u);
        dy = (uint16_t)(v.step1 >> 8u);
        v.y = (int16_t)(uint16_t)(y - dy);
        Rastan_DcbWrite(dcb, &v);
        if (y < dy)
        {
            Rastan_DcbFree(dcb);
            Rastan_DcbRawCounter6CDecrement();
        }
        return;
    }
    if (actors(p, dcb, type, selector))
        return;
    if (type == RAST_BREAKABLE_BLOCK_TYPE)
    {
        RastanBreakableSchedulerContext context;
        memset(&context, 0, sizeof(context));
        /* $615A/$6162/$617A read absolute slot-zero ACTION2/X/Y. */
        const RastanDcbView livePlayer = Rastan_DcbRead(0u);
        context.playerAction2 = livePlayer.action2;
        context.playerX = (uint16_t)livePlayer.x;
        context.playerY = (uint16_t)livePlayer.y;
        context.prepareCollisionInput = prepare_collision;
        context.collisionInputUser = p;
        context.submitShape = submit_shape;
        context.shapeUser = p;
        context.stageState = &p->breakableStage;
        context.consumeCollisionResult = consume_pickup_collision;
        context.collisionResultUser = p;
        context.audioServices = p->session->audioServices;
        {
            RastanBreakableScheduledResult result = Rastan_BreakableScheduledStep(dcb, &context);
            if (result == RAST_BREAKABLE_SCHEDULED_BROKEN)
                ++p->blockBreaks;
            if (result != RAST_BREAKABLE_SCHEDULED_UNSUPPORTED)
                return;
        }
    }
    if (type == RAST_BATTLE_AXE_PICKUP_TYPE || type == RAST_MACE_PICKUP_TYPE ||
       type == RAST_FIRE_SWORD_PICKUP_TYPE) {
        RastanWeaponPickupSchedulerContext context;
        memset(&context, 0, sizeof(context));
        context.currentScore = p->score.score;
        /* Native D18 gate rejects projectile collection after $3FC1.
         * Do not suppress the shared projectile hit/impact effects. */
        context.prepareCollisionInput = prepare_collision; context.collisionInputUser = p;
        context.submitShape = pickup_shape;
        context.shapeUser = p;
        context.consumeCollisionResult = consume_pickup_collision;
        context.collisionResultUser = p;
        context.audioServices = p->session->audioServices;
        context.setWeaponSelector = set_weapon;
        context.weaponSelectorUser = p;
        context.setSpecialWeaponDuration = set_duration;
        context.durationUser = p;
        context.awardScore = award;
        context.scoreUser = p;
        context.persistentOr45F1 = persistent_or;
        context.persistentUser = p;
        context.setFireSwordPackedState = set_fire_persistence;
        context.fireSwordPackedStateUser = p;
        {
            RastanWeaponPickupScheduledResult result = Rastan_WeaponPickupScheduledStep(dcb, &context);
            if (result == RAST_WEAPON_PICKUP_SCHEDULED_COLLECTED)
                ++p->weaponsCollected;
            if (result != RAST_WEAPON_PICKUP_SCHEDULED_UNSUPPORTED)
                return;
        }
    }
    if (type == RAST_SWINGING_ROPE_TYPE)
    {
        RastanSwingingRopeSchedulerContext context;
        memset(&context, 0, sizeof(context));
        context.cameraX = p->camera.virtualX;
        context.cameraY = p->camera.virtualY;
        context.currentFrame = p->engine.frameCounter;
        context.playerDeltaX = (uint16_t *) & p->player.rawA0;
        context.playerDeltaY = (uint16_t *) & p->player.rawA2;
        context.readWord24 = memory_read;
        context.readUser = p;
        context.callRenderer = rope_render;
        context.rendererUser = p;
        if (Rastan_SwingingRopeScheduledStep(dcb, &context) != RAST_ROPE_SCHEDULED_UNSUPPORTED)
            return;
    }
    if (p->error == 0u)
    {
        p->errorDcb = dcb;
        p->errorType = type;
        fail(p, 7u, 0x023414u + (uint32_t)type);
    }
}
/* These owners submit all their body parts at the published native pose,
 * except the explicitly pre-movement or derived anchors below. Do not
 * admit arbitrary DCB types: static scenery, effects and separate boss
 * weapon/extension owners have different draw semantics. */
static CeimGSPoseKind dispatch_motion_kind(uint16_t type, unsigned *mx, unsigned *my)
{
    *mx = 4u;
    *my = 8u;
    switch (type)
    {
    case 0x1Eu: *my=16u;return CEIMGS_POSE_BODY; /* Sword's native jump arc. */
    case 0x20u:case 0x2Au:case 0x40u:case 0x4Cu:case 0x62u:
        return CEIMGS_POSE_BODY; /* Bug, DCBB, snake, goat, skeleton. */
    case 0x26u:*mx=6u;return CEIMGS_POSE_BODY; /* Chimera triple-X leap. */
    case 0x2Cu:return CEIMGS_POSE_BODY; /* Medusa. */
    case 0x28u:*mx=6u;*my=6u;return CEIMGS_POSE_ANCHOR; /* Fireball post-move. */
    case 0x22u:case 0x3Eu:*mx = 3u; *my = 0u; return CEIMGS_POSE_PREMOVE;
    case 0x10u:*mx = 8u; *my = 14u; return CEIMGS_POSE_PREMOVE;
    case 0x14u:return CEIMGS_POSE_PREMOVE; /* Scripted rock. */
    case 0x78u:*mx=0u;return CEIMGS_POSE_PREMOVE; /* Falling icicle only. */
    case 0x48u:*mx=6u;*my=12u;return CEIMGS_POSE_ANCHOR; /* Fish draw orbit. */
    case 0x3Cu:*mx=0u;*my=16u;return CEIMGS_POSE_ANCHOR; /* Pulsing flame. */
    case 0x60u:*mx=0u;*my=10u;return CEIMGS_POSE_ANCHOR; /* Falling cloud. */
    default:return CEIMGS_POSE_ACCEPTED;
    }
}

static void finish_dispatch_motion(CeimGSPlay *p, RastanDcbIndex d,
    const RastanDcbView *entry, const unsigned first[RAST_DRAW_QUEUE_COUNT],
    CeimGSPoseKind kind, unsigned mx, unsigned my)
{
    const RastanDcbView v = Rastan_DcbRead(d);
    if (v.type != entry->type)
        return;
    if (v.type == 0x78u && (entry->action1 != 0u || v.action1 != 0u))
        return;
    if (v.type == 0x60u && (entry->action1 != 6u || v.action1 != 6u))
        return;
    if (kind == CEIMGS_POSE_BODY)
    {
        record_body_ranges(p, d, entry, &v, first, mx, my, 0u, 0u);
        return;
    }
    for (unsigned q = 0u; q < RAST_DRAW_QUEUE_COUNT; ++q)
    {
        const unsigned end = p->queues.countBytes[q] / 2u;
        if (end <= first[q])
            continue;
        int16_t x = v.x, y = v.y;
        if (kind == CEIMGS_POSE_PREMOVE)
        {
            x = entry->x;
            y = entry->y;
        }
        else if (v.type == 0x48u)
        {
            /* Fish keeps its base in the DCB; the one actually queued
             * sprite carries the orbit origin. Decode the native address. */
            if (end != first[q] + 1u)
                continue;
            const uint16_t address = (uint16_t)(p->queues.entry[q][first[q]].screenAddress+
                p->pipeline.scrollOffset);
            if (address < 0x2000u || address >= 0x2000u + 200u * 160u)
                continue;
            const unsigned local = address - 0x2000u;
            x = (int16_t)(p->camera.virtualX + local % 160u - 16u);
            y = (int16_t)(p->camera.virtualY + local / 160u - 24u);
        }
        else if (v.type == 0x3Cu)
            y = (int16_t)(v.y - v.step1);
        else if (v.type == 0x60u)
            y = (int16_t)(entry->y + entry->step1);
        record_motion_range(p, d, entry, &v, x, y, q, first[q], end, kind, q + 1u, mx, my);
    }
}

static void dispatch(RastanDcbIndex d, RastanDcbType type, uint16_t selector, void *user)
{
    CeimGSPlay *p = user;
    RastanDcbIndex saved = p->scoreSourceDcb;
    unsigned mx, my, first[RAST_DRAW_QUEUE_COUNT] = {0};
    const CeimGSPoseKind kind = dispatch_motion_kind(type, &mx, &my);
    RastanDcbView entry = {0};
    if (kind != CEIMGS_POSE_ACCEPTED)
    {
        entry = Rastan_DcbRead(d);
        motion_queue_starts(p, first);
    }
    p->scoreSourceDcb = d;
    dispatch_body(d, type, selector, user);
    p->scoreSourceDcb = saved;
    if (kind != CEIMGS_POSE_ACCEPTED && p->error == 0u)
        finish_dispatch_motion(p, d, &entry, first, kind, mx, my);
    p->encounterFrame.playerX = p->player.posX;
    p->encounterFrame.playerY = p->player.posY;
    p->encounterFrame.activeDcbCount = Rastan_DcbRawCounter6C();
}

static void activate(void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    RastanFixedActivationDispatchResult r;
    RastanDcbView slot = Rastan_DcbRead(0u);
    /* During $8B9E, $487D callbacks already see the current resident player
     * lanes. The C views must share them before this mid-controller service,
     * as well as at the later Pass251 pipeline publication. */
    slot.life = p->player.life; slot.action1 = p->player.action1; slot.action2 = p->player.action2;
    slot.step1 = p->player.step1;
    slot.step2 = p->player.step2;
    slot.face = p->player.face;
    slot.x = (int16_t)p->player.posX;
    slot.y = (int16_t)p->player.posY;
    slot.xtra1 = p->player.weaponSelector;
    slot.xtra3 = p->player.raw30D9;
    slot.xtra4 = (uint16_t)p->player.horizontalMomentum;
    slot.xtra5 = p->player.saved31C9;
    Rastan_DcbWrite(0u, &slot);
    r = Rastan_FixedActivationScanAndExecute(
        p->session->newGame.phaseIndex, p->player.posX, p->player.posY, &p->fixed);
    slot = Rastan_DcbRead(0u);
    p->player.life = slot.life;
    p->player.action1 = slot.action1;
    p->player.action2 = slot.action2;
    p->player.step1 = slot.step1;
    p->player.step2 = slot.step2;
    p->player.face = slot.face;
    p->player.posX = (uint16_t)slot.x;
    p->player.posY = (uint16_t)slot.y;
    p->player.weaponSelector = slot.xtra1;
    p->player.raw30D9 = slot.xtra3;
    p->player.horizontalMomentum = (int16_t)slot.xtra4;
    p->player.saved31C9 = slot.xtra5;
    if (r.matched)
    {
        p->lastFixedCallback = r.match.callback;
        p->lastFixedRecord = r.match.recordOffset;
    }
    if (r.matched && r.execution.status != RAST_FIXED_CALLBACK_EXEC_OK)
        fail(p, 8u, r.execution.callbackAddress);
}

static void publish_player_scores(CeimGSPlay *p)
{
    unsigned active = p->session->newGame.activePlayer;
    p->session->health.scoreboard.currentPlayer = (uint16_t)active;
    memory_write(0x022A3Du, (uint16_t)active, p);
    for (unsigned i = 0u; i < 2u; ++i)
    {
        uint32_t score = i == active ? p->score.score :
            ((uint32_t)p->turn.saved[i].scoreHigh << 16u) | p->turn.saved[i].scoreLow;
        memory_write(0x022A3Fu + i * 4u, (uint16_t)score, p);
        memory_write(0x022A41u + i * 4u, (uint16_t)(score >> 16u), p);
    }
}

static int redraw_play_hud(CeimGSPlay *p, uint16_t health, uint16_t reserves)
{
    /* $099D -> $1527/$3635 reads score words from native memory. The
     * production live owners must publish them before READY or a phase HUD
     * rebuild; waiting for the next gameplay status frame shows stale digits. */
    publish_player_scores(p);
    memory_write(0x5Cu, (uint16_t)p->score.score, p);
    memory_write(0x5Eu, (uint16_t)(p->score.score >> 16u), p);
    memory_write(0x60u, p->session->health.scoreboard.highScoreLo, p);
    memory_write(0x62u, p->session->health.scoreboard.highScoreHi, p);
    return CeimGS_SessionRedrawHud(p->session, health, reserves);
}

static int enter_loaded_phase(CeimGSPlay *p)
{
    CeimGSSession *s = p->session;
    const RastanCheckpointDef *checkpoint = &g_rastanCheckpoints[g_rastanPhaseCheckpointRanges[s->newGame.phaseIndex].first];
    uint16_t fixedState[RAST_FIXED_ACTIVATION_RECORD_COUNT];
    RastanInitialViewportCall call;
    RastanUpdateHRequest request;
    RastanUpdateHResult result;
    RastanItemHudIo hud;
    uint16_t c068 = 0u;
    size_t i;
    /* Native resources are already decoded by their original owners. This is
     * the $1F1C rebuild tail after successful phase resource loading, not a
     * replacement disk-protection/retry implementation. Phase 0 has no overlay. */
    /* $1F1C rebuild clears the stage page before installing the new view.
     * Clear visible side margins too; old queued sprites must not cross phases. */
    for (i = 0x2F00u; i < 0x9300u; ++i)
    {
        p->screen[i] = 0u;
        s->bank01[i] = 0u;
        s->bankE1[i] = 0u;
    }
    /* Retail loader $2391..$240A writes32 repeated words per map row into
     * persistent E1:A000. Other rows retain their previous bank contents;
     * native ground lookahead may read them (reported 3A E1:A406). */
    for (i = 0u; i < s->resources->stage.rowWordCount; ++i)
    {
        uint16_t value = s->resources->stage.rowLookup[i];
        s->bankE1[0xA000u + i * 2u] = (uint8_t)value;
        s->bankE1[0xA001u + i * 2u] = (uint8_t)(value >> 8u);
    }
    Rastan_DcbRuntimeReset();
    Rastan_DcbRuntimeInitPlayerBase();
    memset(p->wingedActors, 0, sizeof(p->wingedActors));
    memset(p->harpieActors, 0, sizeof(p->harpieActors));
    memset(p->greenActors, 0, sizeof(p->greenActors));
    memset(p->swordActors, 0, sizeof(p->swordActors));
    memset(p->skeletonActors, 0, sizeof(p->skeletonActors));
    memset(p->serpentActors, 0, sizeof(p->serpentActors));
    memset(p->goatActors, 0, sizeof(p->goatActors));
    memset(p->kemmlerActors, 0, sizeof(p->kemmlerActors));
    memset(p->mantisActors, 0, sizeof(p->mantisActors));
    /* Released $20B4/$20B6 STZ DP66/68 on the phase rebuild path. */
    p->encounterState.encounterCooldown = 0u; p->encounterState.dp68 = 0u;
    p->player.posX = checkpoint->playerX;
    p->player.posY = checkpoint->playerY;
    p->player.face = checkpoint->face;
    p->player.life = s->newGame.playerHealth;
    s->heartbeatSuppressed = (unsigned)(p->player.life == 0u);
    p->player.rawA8 = (int16_t)s->newGame.dpA8;
    p->player.ringState45E7 = (int16_t)s->newGame.ringTimer;
    /* Released $1AD9-$1AF4: initial/changed phases need the same stall-clock
     * publications as the existing same-phase respawn owner. */
    p->engine.dpB4 = 0u; p->engine.dpB6 = 0x00E0u;
    p->engine.dpB8 = memory_read(0x0229FFu + s->newGame.phaseIndex * 2u, p);
    p->engine.dpBA = 0u;
    p->engine.dpBC = checkpoint->playerX;
    p->camera.oldPlayerX = checkpoint->playerX;
    p->camera.oldPlayerY = checkpoint->playerY;
    p->camera.virtualX = checkpoint->viewX;
    p->camera.virtualY = checkpoint->viewY;
    /* $26E6 rewrites only this phase's slice. Preserve every other authored
     * placement word instead of supplying an uninitialized temporary table. */
    for (i = 0u; i < RAST_FIXED_ACTIVATION_RECORD_COUNT; ++i)
        fixedState[i] = memory_read(0x0245F1u + (uint32_t)i * 2u, p);
    (void)Rastan_FixedActivationPreparePhase(p->session->newGame.phaseIndex,fixedState,RAST_FIXED_ACTIVATION_RECORD_COUNT); /* false is retail carry clear for boss slices */
    for (i = 0u; i < RAST_FIXED_ACTIVATION_RECORD_COUNT; ++i)
        memory_write(0x0245F1u + (uint32_t)i * 2u, fixedState[i], p);
    if (!Rastan_AntiPiracyPublish(&c068, s->resources->resident02 + 0xCF0Au, 131u,
        s->bank01 + 0x0610u, sizeof(s->bank01)-0x0610u,
        s->bank00 + 0x0610u, sizeof(s->bank00)-0x0610u))return 0;
    if (!section_special(p))
        return 0;
    if (!redraw_play_hud(p, p->player.life, p->engine.reserveLives))
        return 0;
    Rastan_ClearCheckpointPalette(CeimGS_SessionWrite8, s);
    call = Rastan_BuildRespawnViewportCall(p->session->newGame.phaseIndex, checkpoint->viewX, checkpoint->viewY);
    request.stackAddress = call.stackAddress;
    request.worldX = call.x;
    request.worldY = call.y;
    request.lineCount = 160u;
    request.mapWidthBytes = s->resources->stage.widthBytes;
    if (!Rastan_UpdateHExecute(&request, memory_read, screen_write, p, &result))
        return 0;
    for (i = 0u; i < 32u; ++i)
    {
        s->bank01[0x9E20u + i] = s->resources->resident02[checkpoint->palettePtr + i];
        s->bankE1[0x9E20u + i] = s->bank01[0x9E20u + i];
    }
    hud.read16 = memory_read;
    hud.write16 = memory_write;
    hud.user = p;
    if (!Rastan_HudDefenseClear(&hud) || !Rastan_HudRingClear(&hud) ||
       !Rastan_HudNecklaceClear(&hud) || !Rastan_HudRodClear(&hud))return 0;
    /* Live phase rebuild retains item producers; republish their native HUD
     * consumers instead of leaving all icons cleared. Death bootstrap differs. */
    if ((int16_t)memory_read(0x0245E3u, p) >= 0 && !Rastan_HudDefenseDraw(&hud, memory_read(0x0245E5u, p)))
        return 0;
    if (p->player.ringState45E7 >= 0 && !Rastan_HudRingDraw(&hud))
        return 0;
    if ((int16_t)p->engine.timer45E9 >= 0 && !Rastan_HudNecklaceDraw(&hud))
        return 0;
    if ((int16_t)p->engine.timer45EB >= 0 && !Rastan_HudRodDraw(&hud))
        return 0;
    s->newGame.phaseAuxState = 0u;
    return p->error == 0u && s->memoryErrors == 0u;
}

static int respawn_player(void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    Rastan_DcbRuntimeReset();
    Rastan_DcbRuntimeInitPlayerBase();
    memset(p->wingedActors, 0, sizeof(p->wingedActors));
    memset(p->harpieActors, 0, sizeof(p->harpieActors));
    memset(p->greenActors, 0, sizeof(p->greenActors));
    memset(p->swordActors, 0, sizeof(p->swordActors));
    memset(p->skeletonActors, 0, sizeof(p->skeletonActors));
    memset(p->serpentActors, 0, sizeof(p->serpentActors));
    memset(p->goatActors, 0, sizeof(p->goatActors));
    memset(p->kemmlerActors, 0, sizeof(p->kemmlerActors));
    memset(p->mantisActors, 0, sizeof(p->mantisActors));
    memset(&p->player, 0, sizeof(p->player));
    memset(&p->offense, 0, sizeof(p->offense));
    Rastan_PlayerPipelineInitRetailState(&p->pipeline);
    Rastan_RestoreStackInit(&p->restore);
    Rastan_DrawQueuesReset(&p->queues);
    Rastan_FireSwordSnapshotReset(&p->snapshot);
    return 1;
}

static int respawn_special(void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    uint16_t c068 = 0u;
    if (p->session->newGame.phaseIndex == 2u || p->session->newGame.phaseIndex == 5u || p->session->newGame.phaseIndex == 8u || p->session->newGame.phaseIndex == 9u || p->session->newGame.phaseIndex == 10u || p->session->newGame.phaseIndex == 11u)
        return section_special(p);
    return Rastan_AntiPiracyPublish(&c068, p->session->resources->resident02 + 0xCF0Au, 131u,
        p->session->bank01 + 0x0610u, sizeof(p->session->bank01)-0x0610u,
        p->session->bank00 + 0x0610u, sizeof(p->session->bank00)-0x0610u);
}

static int respawn_fixed(void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    uint16_t words[RAST_FIXED_ACTIVATION_RECORD_COUNT];
    size_t i;
    for (i = 0; i < RAST_FIXED_ACTIVATION_RECORD_COUNT; ++i)
        words[i] = memory_read(0x0245F1u + (uint32_t)i * 2u, p);
    (void)Rastan_FixedActivationPreparePhase(p->session->newGame.phaseIndex, words, RAST_FIXED_ACTIVATION_RECORD_COUNT);
    for (i = 0; i < RAST_FIXED_ACTIVATION_RECORD_COUNT; ++i)
        memory_write(0x0245F1u + (uint32_t)i * 2u, words[i], p);
    return 1;
}

static int respawn_clear_palette(void *user)
{ Rastan_ClearCheckpointPalette(CeimGS_SessionWrite8, ((CeimGSPlay *)user)->session); return 1; }
static int respawn_view(uint16_t x, uint16_t y, bool carry, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    RastanInitialViewportCall call;
    RastanUpdateHRequest request;
    RastanUpdateHResult result;
    (void)carry;
    call = Rastan_BuildRespawnViewportCall(p->session->newGame.phaseIndex, x, y);
    request.stackAddress = call.stackAddress;
    request.worldX = call.x;
    request.worldY = call.y;
    request.lineCount = 160u;
    request.mapWidthBytes = p->session->resources->stage.widthBytes;
    return Rastan_UpdateHExecute(&request, memory_read, screen_write, p, &result);
}

static int respawn_palette(uint16_t source, uint16_t count, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    unsigned i;
    /* Publish to the visible palette as at initial entry: HUD restores C035
     * with SHR shadowing disabled, so a bank-$01 write alone stays hidden. */
    for (i = 0; i < count; ++i)
    {
        uint8_t value = p->session->resources->resident02[source + i];
        CeimGS_SessionWrite8(0x019E20u + i, value, p->session);
        CeimGS_SessionWrite8(0xE19E20u + i, value, p->session);
    }
    return 1;
}

static int respawn_audio(uint16_t a, uint16_t x, void *user)
{ (void)a; (void)x; ++((CeimGSPlay *)user)->mutedAudioRequests; return 1; }
static int respawn_audio_tail(uint16_t lo, uint16_t hi, void *user)
{ (void)lo; (void)hi; (void)user; return 1; }
static void native_text(CeimGSPlay *p, const uint8_t *text, unsigned size, uint16_t x, uint16_t y, uint16_t style)
{
    RastanTextRendererIo io;
    unsigned i;
    for (i = 0; i < size; ++i)
        CeimGS_SessionWrite8(0x02D194u + i, text[i], p->session);
    io.read8 = CeimGS_SessionRead8;
    io.write8 = CeimGS_SessionWrite8;
    io.user = p->session;
    if (!Rastan_TextRenderCounted(&io, 0xD194u, &x, y, style))
        fail(p, 18u, 0x02CFBBu);
}

static int finish_respawn(CeimGSPlay *p)
{
    RastanRespawnServices services;
    RastanRespawnExecution result;
    RastanItemHudIo hud = {memory_read, memory_write, p}; RastanRespawnState *r = &p->respawn;
    memset(&services, 0, sizeof(services));
    services.user = p;
    services.dcbPlayerBootstrap8B5E = respawn_player;
    services.sectionSpecialInit41FD = respawn_special;
    services.fixedActivation26E6 = respawn_fixed;
    services.clearCheckpointPalette296C = respawn_clear_palette;
    services.buildInitialViewport03C7 = respawn_view;
    services.installCheckpointPalette = respawn_palette;
    services.itemHudIo = &hud;
    services.phaseAudioInit030000 = respawn_audio;
    services.publishPhaseAudioTail = respawn_audio_tail;
    /* Same-phase READY/wait ran asynchronously; resume at the original common
     * $1A80 entry without replaying a blocking wait inside a window callback. */
    if (Rastan_RespawnBootstrap(RASTAN_RESPAWN_ENTRY_PHASE_CHANGED, r, &services, &result) != RASTAN_RESPAWN_OK)
    {
        fail(p, 18u, (uint32_t)result.failedService);
        return 0;
    }
    p->player.posX = r->playerX;
    p->player.posY = r->playerY;
    p->player.face = r->facing;
    set_weapon(r->weapon, p);
    p->player.life = r->health;
    p->player.rawA8 = (int16_t)r->rawA8;
    p->player.ringState45E7 = (int16_t)r->raw45E7;
    p->session->heartbeatSuppressed = 0u;
    p->camera.oldPlayerX = r->playerX;
    p->camera.oldPlayerY = r->playerY;
    p->camera.virtualX = r->viewX;
    p->camera.virtualY = r->viewY;
    p->encounterState.encounterCooldown = r->dp66;
    p->encounterState.dp68 = r->raw68;
    p->engine.dpB4 = r->dpB4;
    p->engine.dpB6 = r->dpB6;
    p->engine.dpB8 = r->dpB8;
    p->engine.dpBA = r->dpBA;
    p->engine.dpBC = r->dpBC;
    p->engine.frameCounter = 0u;
    p->engine.sessionTransitionRequest = 0u;
    p->engine.timer45E9 = r->raw45E9;
    p->engine.timer45EB = r->raw45EB;
    memory_write(0x0245E3u, r->raw45E3, p);
    memory_write(0x0245E7u, r->raw45E7, p);
    if (!redraw_play_hud(p, r->health, p->engine.reserveLives))
        return 0;
    /* HUD $099D copies 64 bytes at $019E00, including the level palette.
     * Republish the checkpoint $02:1E25 selection after that native redraw,
     * preserving the original $1A80 palette as the final publication. */
    if (!respawn_palette(r->checkpointPalettePtr, RASTAN_RESPAWN_PALETTE_BYTES, p))
        return 0;
    p->session->health.scoreboard.cachedScoreLo = 0xFFFFu;
    p->session->health.scoreboard.cachedScoreHi = 0xFFFFu;
    p->nextPc = RASTAN_SESSION_PREP_PC;
    ++p->respawns;
    return 1;
}

static void continue_clear(void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    uint32_t a;
    /* The standalone continue screen replaces gameplay, including the HUD.
     * Clear all 200 SHR pixel rows before throne/text presentation; retain
     * scanline controls and palettes beyond $9CFF. */
    for (a = 0x2000u; a <= 0x9CFFu; ++a)
        CeimGS_SessionWrite8(0x010000u + a, 0u, p->session);
}

static void continue_text(uint16_t x, uint16_t y, const char *text, void *user);
static int begin_round_intro(CeimGSPlay *p)
{
    const uint8_t phase = (uint8_t)p->session->newGame.phaseIndex;
    const RastanTransitionDef *t = Rastan_GetTransitionForPhase(phase);
    unsigned i;
    uint8_t savedShadow = p->session->resources->artE0[0xC035u];
    /* $230B: phase-selected ENDPIC -> $01:2000, native narrative/$2415 palette. */
    if (t == NULL || !(phase == 12u ? CeimGS_LoadGameEnding(p->session->resources) :
        CeimGS_LoadPhase(p->session->resources, phase))) { fail(p, 20u, 0x0222CBu); return 0; }
    p->session->resources->artE0[0xC035u] = (uint8_t)(savedShadow & 0xE7u);
    for (i = 0u; i < 32000u; ++i)
        CeimGS_SessionWrite8(0x012000u + i, p->session->resources->roundIntro[i], p->session);
    for (i = 0u; i < 200u; ++i)
        CeimGS_SessionWrite8(0x019D00u + i, 0u, p->session);
    for (i = 0u; i < 32u; ++i)
        CeimGS_SessionWrite8(0x019E00u + i, p->session->resources->resident02[0x2415u + i], p->session);
    for (i = 0u; i < t->lineCount; ++i)
        continue_text(t->lines[i].x, t->lines[i].y, t->lines[i].text, p);
    p->session->resources->artE0[0xC035u] = savedShadow;
    p->session->audioSequenceOverride = 0x033FDEu;
    p->roundIntroPending = 0;
    p->roundIntroActive = 1;
    p->roundIntroAudioDone = 0;
    p->roundIntroDelay = 0u;
    ++p->respawns; /* Audio generation: quiesce boss music, start $03:3FDE. */
    return p->error == 0u;
}

static void continue_throne(uint16_t x, uint16_t y, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    RastanThronePlan plan;
    unsigned row, i;
    if (!Rastan_BuildThroneBlit(x, y, &plan))
    {
        fail(p, 21u, 0x020B0Bu);
        return;
    }
    for (row = 0u; row < plan.rowCount; ++row)
        for (i = 0u; i < plan.spans[row].bytes; ++i)
            CeimGS_SessionWrite8(plan.spans[row].destination + i,
                CeimGS_SessionRead8(plan.spans[row].source + i, p->session), p->session);
}

static void continue_text(uint16_t x, uint16_t y, const char *text, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    uint8_t counted[64];
    unsigned i, n = (unsigned)strlen(text);
    if (n > 63u)
    {
        fail(p, 21u, 0x02CFBBu);
        return;
    }
    counted[0] = (uint8_t)n;
    for (i = 0u; i < n; ++i)
        counted[i + 1u] = (uint8_t)(text[i] | 0x80u);
    /* $0876 publishes the current credit glyph before drawing its template. */
    if (strcmp(text, "CREDITS 0") == 0)
        counted[n] = p->continueState.creditGlyph;
    native_text(p, counted, n + 1u, x, y, 0xEEEEu);
}

static void continue_palette(uint16_t src, uint16_t dst, uint16_t count, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    unsigned i;
    for (i = 0; i < count; ++i)
        CeimGS_SessionWrite8(0x010000u + dst + i,
        CeimGS_SessionRead8(0x020000u + src + i, p->session), p->session);
}

static void continue_count(uint16_t value, uint16_t x, uint16_t y, void *user)
{
    CeimGSPlay *p = (CeimGSPlay *)user;
    RastanNumericText text;
    uint8_t b[6];
    if (!Rastan_FormatU16(value, 2u, &text))
    {
        fail(p, 21u, 0x02CFC0u);
        return;
    }
    b[0] = text.length;
    memcpy(b + 1u, text.text, text.length);
    native_text(p, b, text.length + 1u, x, y, 0xEEEEu);
}

static int16_t continue_input(void *user)
{ return (((CeimGSPlay *)user)->keys & RASTAN_WIN_KEY_ATTACK) ? (int16_t)0x8000u : 0; }
static RastanContinuePromptServices continue_services(CeimGSPlay *p)
{
    RastanContinuePromptServices s;
    memset(&s, 0, sizeof(s));
    s.partialPageClear298D = continue_clear;
    s.presentThrone0B0B = continue_throne;
    s.drawText = continue_text;
    s.publishShadowPalette = continue_palette;
    s.drawCountdown = continue_count;
    s.currentInputX = continue_input;
    s.user = p;
    return s;
}

static int begin_respawn(CeimGSPlay *p, bool consumeLife)
{
    int16_t reserves = (int16_t)p->engine.reserveLives;
    /* All death sources converge here, including fatal terrain. Prevent an
     * attack held through the READY/continue sequence from retriggering. */
    p->attackReleaseRequired = 1u;
    p->session->heartbeatSuppressed = 1u;
    RastanDeathDecision decision = consumeLife ? Rastan_ConsumeReserveLife(&reserves, p->engine.credits) : RASTAN_DEATH_RESPAWN;
    p->engine.reserveLives = (uint16_t)reserves;
    p->score.reserveLives = reserves;
    if (decision == RASTAN_DEATH_OFFER_CONTINUE)
    {
        RastanContinuePromptServices services = continue_services(p);
        uint16_t c035 = memory_read(0xE0C035u, p);
        memory_write(0xE0C035u, (uint16_t)(c035 & 0xFFE7u), p);
        Rastan_ContinueBegin(&p->continueState, c035, p->engine.credits, &services);
        return p->error == 0u;
    }
    if (decision != RASTAN_DEATH_RESPAWN)
    {
        p->gameOverPending = 1u;
        return 1;
    }
    return CeimGS_PlayNextTurn(p) > 0;
}

int CeimGS_PlayNextTurn(CeimGSPlay *p)
{
    RastanSessionTransitionState *t = &p->turn;
    RastanSessionTransitionResult selection;
    RastanRespawnPresentation presentation;
    unsigned oldPlayer = p->session->newGame.activePlayer;
    t->activePlayer = (uint16_t)oldPlayer;
    t->playerMode = p->engine.playerMode;
    t->phaseIndex = p->session->newGame.phaseIndex;
    t->playerX = p->player.posX;
    t->playerY = p->player.posY;
    t->reserveLives = (int16_t)p->engine.reserveLives;
    t->credits = p->engine.credits;
    t->scoreLow = (uint16_t)p->score.score;
    t->scoreHigh = (uint16_t)(p->score.score >> 16u);
    t->extraLifeProgress = p->score.extraLifeProgress;
    selection = Rastan_SessionSelectAfterDeath(t);
    if (selection == RASTAN_SESSION_TRANSITION_RETURN_FRONTEND)
        return 0;
    if (selection == RASTAN_SESSION_TRANSITION_RESPAWN_PHASE_CHANGED)
    {
        if (!CeimGS_LoadPhase(p->session->resources, (uint8_t)t->phaseIndex))
        {
            fail(p, 20u, 0x0219F6u);
            return -1;
        }
        /* Same decoded-map publication as $2391..$240A on live phase entry. */
        for (size_t i = 0u; i < p->session->resources->stage.rowWordCount; ++i)
            memory_write(0xE1A000u + (uint32_t)i * 2u, p->session->resources->stage.rowLookup[i], p);
        p->camera.mapWidthBytes = p->session->resources->stage.widthBytes;
    }
    p->session->newGame.activePlayer = t->activePlayer;
    p->session->newGame.phaseIndex = t->phaseIndex;
    p->session->newGame.phaseAuxState = 0u;
    p->session->newGame.credits = t->credits;
    for (unsigned i = 0u; i < 2u; ++i)
    {
        const RastanSavedPlayerState *saved = &t->saved[i];
        memory_write(0x022A47u + i * 2u, saved->extraLifeProgress, p);
        memory_write(0x022A4Bu + i * 2u, saved->playerX, p);
        memory_write(0x022A4Fu + i * 2u, saved->playerY, p);
        memory_write(0x022A53u + i * 2u, saved->phaseIndex, p);
        memory_write(0x022A57u + i * 2u, (uint16_t)saved->reserveLives, p);
        memory_write(0x022A5Bu + i * 2u, saved->credits, p);
    }
    p->engine.savedReserveLives0 = (uint16_t)t->saved[0].reserveLives;
    p->engine.savedReserveLives1 = (uint16_t)t->saved[1].reserveLives;
    p->engine.savedCredits0 = t->saved[0].credits;
    p->engine.savedCredits1 = t->saved[1].credits;
    p->engine.reserveLives = (uint16_t)t->reserveLives;
    p->engine.credits = t->credits;
    p->score.reserveLives = t->reserveLives;
    p->score.extraLifeProgress = t->extraLifeProgress;
    p->score.score = ((uint32_t)t->scoreHigh << 16u) | t->scoreLow;
    p->player.posX = t->playerX;
    p->player.posY = t->playerY;
    memory_write(0x022A2Du, t->phaseIndex, p);
    memory_write(0x022A39u, t->credits, p);
    memory_write(0x64u, t->extraLifeProgress, p);
    memory_write(0x029D2Bu, 0x9B23u, p);
    p->session->health.scoreboard.activeScoreLo = t->scoreLow;
    p->session->health.scoreboard.activeScoreHi = t->scoreHigh;
    p->session->health.scoreboard.cachedScoreLo = 0xFFFFu;
    p->session->health.scoreboard.cachedScoreHi = 0xFFFFu;
    p->gameOverPending = 0u;
    p->scene.valid = 0u;
    p->attackReleaseRequired = 1u;
    memset(&p->inputLatch, 0, sizeof(p->inputLatch));
    /* Death resets equipment in the common $1A80 bootstrap; the other
     * player's equipment is deliberately not part of the saved-player lanes. */
    memset(&p->respawn, 0, sizeof(p->respawn)); p->respawn.phaseIndex = p->session->newGame.phaseIndex;
    p->respawn.activePlayer = t->activePlayer;
    p->respawn.reserveLives = p->engine.reserveLives;
    p->respawn.playerX = p->player.posX;
    p->respawn.playerY = p->player.posY;
    if (!Rastan_BuildRespawnPresentation(p->session->newGame.phaseIndex,
        p->session->newGame.activePlayer, &presentation))return -1;
    /* READY announces the new life: publish its full bar immediately, while
     * gameplay bootstrap/checkpoint restoration still waits for the native delay. */
    if (!redraw_play_hud(p, 48u, p->engine.reserveLives))
        return -1;
    native_text(p, presentation.playerReady, sizeof(presentation.playerReady),
        presentation.playerReadyX, presentation.playerReadyY, 0xFFFFu);
    native_text(p, presentation.enteringRound, sizeof(presentation.enteringRound),
        presentation.enteringRoundX, presentation.enteringRoundY, 0xFFFFu);
    /* Windows UX override: 1.5 seconds, not $00B4 gameplay timer calls. */
    p->respawnWait = CEIMGS_RESPAWN_READY_MS; return p->error == 0u ? 1 : -1;
}
/* Bind the original subsystems to the production memory and service owners.
 * This is the actual gameplay entry, shared by normal session startup and
 * its subsequent controller execution, not a stand-alone enemy simulation. */
CeimGSPlay *CeimGS_PlayEnter(CeimGSSession *s)
{
    CeimGSPlay *p;
    if (s == NULL || !s->hudReady)
        return NULL;
    p = (CeimGSPlay *)calloc(1u, sizeof(*p));
    if (p == NULL)
        return NULL;
    p->session = s;
    p->enhancedSeed = CeimGS_WingedManSeed(s->clock.mmss, s->clock.yyhh,
        s->clock.mmdd, s->clock.dayOfWeek);
    p->terrain.readWord24 = memory_read;
    p->terrain.user = p;
    p->playerTerrain.readWord24 = player_terrain_read;
    p->playerTerrain.user = p;
    p->encounterContext.rng = rng;
    p->encounterContext.readWord24 = memory_read;
    p->encounterContext.dispatch = fortress_encounter;
    p->encounterContext.user = p;
    p->camera.terrainMemory = &p->terrain;
    p->camera.mapWidthBytes = s->resources->stage.widthBytes;
    p->camera.updateHReadWord = memory_read;
    p->camera.updateHWriteWord = screen_write;
    p->camera.updateHUser = p;
    p->camera.updateVReadWord = memory_read;
    p->camera.updateVWriteWord = screen_write;
    p->camera.updateVUser = p;
    p->camera.integrityState = &p->integrity;
    p->camera.integrityReadWord = integrity_read;
    p->camera.integrityReadUser = p;
    p->integrity.selectorState = 0x8000u;
    p->moveServices.terrain = &p->playerTerrain;
    p->moveServices.sampleInput = sample_input;
    p->moveServices.service0087 = sampled_sound;
    p->moveServices.service01B1 = wave_sound;
    p->moveServices.fixedActivation = activate;
    p->moveServices.cameraTail = camera_step;
    p->moveServices.user = p;
    Rastan_PlayerPipelineInitRetailState(&p->pipeline);
    Rastan_RestoreStackInit(&p->restore);
    Rastan_DrawQueuesReset(&p->queues);
    Rastan_FireSwordSnapshotReset(&p->snapshot);
    p->shapeMemory.screen = p->screen;
    p->shapeMemory.screenSize = sizeof(p->screen);
    p->shapeMemory.stack = p->stack;
    p->shapeMemory.stackSize = sizeof(p->stack);
    p->frameShapes.captureQueues = capture_scene;
    p->frameShapes.captureUser = p;
    p->frameShapes.queues = &p->queues;
    p->frameShapes.tables = &s->resources->shapeTables;
    p->frameShapes.code = &s->resources->shapeCode;
    p->frameShapes.restoreState = &p->restore;
    p->frameShapes.memory = &p->shapeMemory;
    p->frameShapes.mixedRestoreBank03 = s->resources->resident03;
    p->frameShapes.mixedRestoreBank03Size = 65518u;
    p->scroll.screen = p->screen;
    p->scroll.screenSize = sizeof(p->screen);
    p->slot0.waveService = boss_wave;
    p->slot0.waveUser = p;
    p->slot0.queues = &p->queues;
    p->slot0.groupBase128 = s->resources->shapeTables.groupBase;
    p->slot0.offense = &p->offense;
    p->fixed.read16 = memory_read;
    p->fixed.write16 = memory_write;
    p->fixed.memoryUser = p;
    p->fixed.rng = rng;
    p->fixed.rngUser = p;
    p->fixed.dcbDispatch = dispatch;
    p->fixed.dcbDispatchUser = p;
    p->collision.offense = &p->offense;
    p->collision.rodBroadcastEnemyType = &p->engine.rodBroadcastEnemyType;
    p->collisionServices.currentTarget = &p->scoreSourceDcb;
    p->collisionServices.contactDamage = collision_contact;
    p->collisionServices.secondaryDamage = collision_secondary;
    p->collisionServices.targetHitSpark = collision_spark;
    p->collisionServices.user = p;
    p->collision.services = &p->collisionServices;
    p->breakableStage.read16 = memory_read;
    p->breakableStage.write16 = memory_write;
    p->breakableStage.user = p;
    p->pipelineServices.playerMoveState = &p->player;
    p->pipelineServices.playerMoveServices = &p->moveServices;
    p->pipelineServices.fireSwordSnapshotState = &p->snapshot;
    p->pipelineServices.dcbDispatch = dispatch;
    p->pipelineServices.dcbDispatchUser = p;
    p->pipelineServices.frameShapesState = &p->frameShapes;
    p->pipelineServices.scrollCopyState = &p->scroll;
    p->engine.reserveLives = s->newGame.reserveLives;
    p->engine.credits = s->newGame.credits;
    p->engine.timer45E9 = s->newGame.necklaceTimer;
    p->engine.timer45EB = s->newGame.rodTimer;
    p->engine.inputDeviceOffset = RASTAN_INPUT_KEYBOARD;
    p->engine.playerMode = memory_read(0x022A3Bu, p);
    p->score.reserveLives = (int16_t)p->engine.reserveLives;
    p->itemHudIo.read16 = memory_read;
    p->itemHudIo.write16 = memory_write;
    p->itemHudIo.user = p;
    p->viewEvents.sampledSfx = view_sampled;
    p->viewEvents.sampledSfxUser = p;
    p->viewEvents.waveSfx = view_wave;
    p->viewEvents.waveSfxUser = p;
    p->hooks.itemHudIo = &p->itemHudIo;
    p->pestWave.scratch = &p->pestScratch;
    p->pestWave.resultOut = &p->pestResult;
    p->hooks.pestWaveBinding = &p->pestWave;
    p->hooks.healthStatusState = &s->health;
    p->hooks.healthStatusOutput = &p->healthOutput;
    s->health.scoreboard.highScoreLo = memory_read(0x60u, p);
    s->health.scoreboard.highScoreHi = memory_read(0x62u, p);
    s->health.scoreboard.cachedScoreLo = memory_read(0x58u, p);
    s->health.scoreboard.cachedScoreHi = memory_read(0x5Au, p);
    p->hooks.playerFrameState = &p->pipeline;
    p->hooks.playerFrameServices = &p->pipelineServices;
    p->presentation.viewport.logicalScreen = p->screen;
    p->presentation.viewport.logicalSize = sizeof(p->screen);
    p->presentation.viewport.visibleBankE1 = s->bankE1;
    p->presentation.viewport.visibleSize = sizeof(s->bankE1);
    p->turn.saved[0].reserveLives = (int16_t)s->newGame.raw2A57;
    p->turn.saved[1].reserveLives = (int16_t)s->newGame.raw2A59;
    p->turn.saved[0].credits = s->newGame.raw2A5B;
    p->turn.saved[1].credits = s->newGame.raw2A5D;
    if (!enter_loaded_phase(p))
    {
        free(p);
        return NULL;
    }
    p->nextPc = RASTAN_SESSION_PREP_PC;
    return p;
}

static void render_score(CeimGSPlay *p, const RastanScoreboardDrawField *field)
{
    RastanNumericText text;
    RastanTextRendererIo io;
    unsigned i;
    uint16_t x = field->x;
    if (!Rastan_FormatU16(field->valueWord, field->digitWidthArg, &text))
    {
        fail(p, 13u, 0x02CFC0u);
        return;
    }
    CeimGS_SessionWrite8(0x02D194u, text.length, p->session);
    for (i = 0u; i < text.length; ++i)
        CeimGS_SessionWrite8(0x02D195u + i, text.text[i], p->session);
    io.read8 = CeimGS_SessionRead8;
    io.write8 = CeimGS_SessionWrite8;
    io.user = p->session;
    if (!Rastan_TextRenderCounted(&io, 0xD194u, &x, field->y, field->style))
        fail(p, 13u, 0x03C10Au);
}

static void publish_status(CeimGSPlay *p)
{
    const RastanHealthStatusOutput *out = &p->healthOutput;
    size_t i;
    unsigned row, column;
    for (i = 0u; i < out->healthBar.writeCount; ++i)
    {
        CeimGS_SessionWrite8(out->healthBar.writes[i].address24, (uint8_t)out->healthBar.writes[i].value, p->session);
        if (out->healthBar.writes[i].width == 2u)
            CeimGS_SessionWrite8(out->healthBar.writes[i].address24 + 1u,
            (uint8_t)(out->healthBar.writes[i].value >> 8u), p->session);
    }
    if (out->scoreboard.activeRedraw)
        render_score(p, &out->scoreboard.active);
    if (out->scoreboard.highScoreRedraw)
        render_score(p, &out->scoreboard.high);
    /* Original $359D continues pulse updates during dying frames. Keep the
     * visual/status model intact; the operator requests silence once dying.
     * The same fatal actions already gate the production damage transition. */
    p->session->heartbeatSuppressed = (unsigned)(p->player.life == 0u ||
        p->player.action1 == 0x14u || p->player.action1 == 0x16u || p->player.action1 == 0x18u);
    if (out->waveRequest.emitted && !p->session->heartbeatSuppressed)
        wave_sound(out->waveRequest.a, out->waveRequest.x, out->waveRequest.y, p);
    if (out->pulseBlit.emitted)
        for (row = 0u; row < out->pulseBlit.rows; ++row)
            for (column = 0u; column < out->pulseBlit.bytesPerRow; ++column)
                CeimGS_SessionWrite8(out->pulseBlit.destinationAddress24+
                    row*out->pulseBlit.destinationStride + column,
                    CeimGS_SessionRead8(out->pulseBlit.sourceAddress24+
                        row*out->pulseBlit.sourceStride + column, p->session), p->session);
}
typedef struct PresentationRead {
    CeimGSResources *resources;
    uint8_t *page;
    int failed;
    CeimGSWaterColors water;
    unsigned frame, cellX, cellY;
    bool waterCell;
} PresentationRead;
static uint16_t presentation_read(uint32_t a, void *user)
{
    PresentationRead *r = user;
    CeimGSResources *s = r->resources;
    if (a >= 0x040000u && a + 1u < 0x040000u + sizeof(s->stageSet))
    {
        const unsigned o = a - 0x040000u;
        const uint16_t word = (uint16_t)(s->stageSet[o] | ((uint16_t)s->stageSet[o + 1u] << 8u));
        if (!r->waterCell)
            return word;
        return CeimGS_WaterWord(word, r->water, r->cellX * 32u + (o & 15u) * 2u,
            r->cellY * 32u + ((o & 511u) / 16u), r->frame);
    }
    if ((a >= 0x063000u && a + 1u < 0x067000u) ||
       (a >= 0xE1A000u && a + 1u < 0xE1A000u + s->stage.rowWordCount * 2u)) {
        const uint16_t word = Rastan_StageReadWord24Callback(a, &s->stage);
        /* UpdateH reads MAP-1 then the aligned MAP word for each tile.
         * The latter identifies the precise cell, before its SET words. */
        if (r->water.valid && a >= RASTAN_UPDATEH_MAP24 && a < 0x067000u &&
           (a & 1u) == 0u) {
            const unsigned cell = (unsigned)((a - RASTAN_UPDATEH_MAP24) / 2u);
            r->waterCell = false;
            if (cell < s->stage.cellCount && s->stage.widthCells != 0u)
            {
                r->cellX = cell % s->stage.widthCells;
                r->cellY = cell / s->stage.widthCells;
                r->waterCell = CeimGS_WaterCell(s->stage.phase, r->cellX, r->cellY, word);
            }
        }
        return word;
    }
    r->failed = 1;
    return 0u;
}

static bool presentation_write(uint16_t a, uint16_t value, void *user)
{
    PresentationRead *r = user;
    r->page[a] = (uint8_t)value;
    r->page[(uint16_t)(a + 1u)] = (uint8_t)(value >> 8u);
    return true;
}

bool CeimGS_ActorPresentationAddress(const CeimGSActorPresentationSample *sample,
    unsigned fraction, uint16_t address, int16_t cameraDx, int16_t cameraDy,
    uint16_t *output)
{
    if (!sample || !output || address < 0x2000u || address >= 0x2000u + 200u * 160u)
        return false;
    if (fraction > 1000u)
        fraction = 1000u;
    /* Use the same signed interpolation/rounding as the camera and player.
     * Keep all parts, including the authored bob and wing pose, together. */
    const int32_t dx = (int16_t)(sample->x - sample->previousX);
    const int32_t dy = (int16_t)(sample->y - sample->previousY);
    const int32_t local = (int32_t)address - 0x2000;
    const int32_t sx = local % 160 + cameraDx + dx*(int32_t)fraction / 1000 - dx;
    const int32_t sy = local / 160 + cameraDy + dy*(int32_t)fraction / 1000 - dy;
    /* Match $34F1's origin band; avoid a horizontal carry into another row. */
    if (sx < 1 || sx > 159 || sy < 0 || sy >= 200)
        return false;
    *output = (uint16_t)(0x2000 + sy * 160 + sx);
    return true;
}

/* Optional visual reconstruction between gameplay updates. Start from the
 * authoritative E1 page, redraw terrain and captured shapes at interpolated
 * coordinates, and use private restoration state. Neither movement nor
 * collision is run here, so changing presentation FPS cannot add game ticks. */
int CeimGS_PlayPresentWater(CeimGSPlay *p, unsigned fraction, int waterAnimation, uint8_t output[65536])
{
    CeimGSScene *s;
    int16_t dx, dy;
    uint16_t x, y;
    RastanInitialViewportCall call;
    RastanUpdateHRequest request;
    RastanUpdateHResult result;
    PresentationRead read = {0};
    RastanDrawQueues queues;
    RastanFrameShapesState shapes;
    RastanShapeExecMemory memory;
    RastanRestoreStackState restore;
    uint16_t shift, playerShift;
    uint8_t omit[RAST_DRAW_QUEUE_COUNT][RAST_DRAW_QUEUE_CAPACITY] = {{0}};
    if (p == NULL || output == NULL)
        return 0;
    memcpy(output, p->session->bankE1, 65536u);
    s = &p->scene;
    if (!s->valid || s->phase != p->session->newGame.phaseIndex || s->respawns != p->respawns || p->outro != NULL || p->roundIntroActive || p->roundIntroPending || p->respawnWait || p->continueState.active || p->gameOverPending)
        return 1;
    if (fraction > 1000u)
        fraction = 1000u;
    dx = (int16_t)(s->cameraX - s->previousX);
    dy = (int16_t)(s->cameraY - s->previousY);
    x = (uint16_t)(s->previousX + (int32_t)dx*(int32_t)fraction / 1000);
    y = (uint16_t)(s->previousY + (int32_t)dy*(int32_t)fraction / 1000);
    memcpy(s->page, output, 65536u);
    read.resources = p->session->resources;
    read.page = s->page;
    read.failed = 0;
    if (waterAnimation && CeimGS_WaterPhase(s->phase))
    {
        /* Native gameplay palette 1 is published to E1 on entry/respawn.
         * Use the visible palette, not a phase's first checkpoint: R3A
         * has three different native palette definitions. */
        read.water = CeimGS_WaterColors(output + 0x9E20u);
        read.frame = p->engine.frameCounter;
    }
    call = Rastan_BuildRespawnViewportCall((uint16_t)s->phase, x, y);
    request.stackAddress = call.stackAddress;
    request.worldX = call.x;
    request.worldY = call.y;
    request.lineCount = 160u;
    request.mapWidthBytes = read.resources->stage.widthBytes;
    if (!Rastan_UpdateHExecute(&request, presentation_read, presentation_write, &read, &result) || read.failed)
        return 0;
    memory = p->shapeMemory;
    memory.screen = s->page;
    memory.stack = s->stack;
    Rastan_RestoreStackInit(&restore);
    shift = (uint16_t)((uint16_t)(s->cameraY - y) * 160u + (uint16_t)(s->cameraX - x));
    /* Move the player's complete multipart pose as one object. Animation and
     * weapon state remain the current gameplay sample; no pixel blending. */
    {
        int16_t px = (int16_t)(s->playerX - s->previousPlayerX), py = (int16_t)(s->playerY - s->previousPlayerY);
        uint16_t ix = (uint16_t)(s->previousPlayerX + (int32_t)px*(int32_t)fraction / 1000);
        uint16_t iy = (uint16_t)(s->previousPlayerY + (int32_t)py*(int32_t)fraction / 1000);
        playerShift = (uint16_t)((uint16_t)(iy - s->playerY) * 160u + (uint16_t)(ix - s->playerX));
    }
    /* Custom rope strokes precede queued sprites in the original draw path. */
    for (unsigned i = 0u; i < s->ropeCount; ++i)
    {
        RastanSwingingRopeRenderResult rope;
        RastanSwingingRopeRenderStatus status;
        status = Rastan_SwingingRopeRender(read.resources->resident03, 65518u, s->rope[i].selector,
            (uint16_t)(s->rope[i].x + s->cameraX - x), (uint16_t)(s->rope[i].y + s->cameraY - y),
            0u, 0x01FFu, &restore, &memory, &rope);
        if (status != RAST_ROPE_RENDER_OK && status != RAST_ROPE_RENDER_REJECTED)
            return 0;
    }
    queues = s->queues;
    for (unsigned q = 0u; q < RAST_DRAW_QUEUE_COUNT; ++q)
        for (unsigned i = 0u; i < queues.countBytes[q] / 2u; ++i)
            queues.entry[q][i].screenAddress = (uint16_t)(queues.entry[q][i].screenAddress + s->scrollOffset + shift+
                ((i >= s->playerFirst[q] && i < s->playerEnd[q]) ? playerShift : 0u));
    /* The current pose stays discrete, but all its layers follow the
     * same world-position interpolation as the camera. Reclip the translated
     * origins before the private draw drain, leaving the native queue alone. */
    for (unsigned i = 0u; i < s->actorCount; ++i)
    {
        const CeimGSActorPresentationSample *actor = &s->actors[i];
        const unsigned q = actor->queue;
        if (q >= RAST_DRAW_QUEUE_COUNT || actor->end > queues.countBytes[q] / 2u)
            continue;
        for (unsigned j = actor->first; j < actor->end; ++j)
        {
            const uint16_t source = (uint16_t)(s->queues.entry[q][j].screenAddress + s->scrollOffset);
            if (!CeimGS_ActorPresentationAddress(actor, fraction, source,
                (int16_t)(s->cameraX - x), (int16_t)(s->cameraY - y),
                &queues.entry[q][j].screenAddress))omit[q][j] = 1u;
        }
    }
    /* Shift only the retained moving tip/shaft draws. The foreground base
     * stays anchored; topology/animation remain the current engine sample.
     * No gameplay state, collision, RNG, audio or restoration history changes. */
    for (unsigned c = 0u; c < s->columnCount; ++c)
    {
        const CeimGSColumnSample *column = &s->columns[c];
        int extent = (int)column->previousExtension+
            ((int)column->extension - (int)column->previousExtension)*(int)fraction / 1000;
        uint16_t delta = (uint16_t)(((int)column->extension - extent) * 160);
        for (unsigned q = 0u; q < RAST_DRAW_QUEUE_COUNT; ++q)
            for (unsigned i = column->first[q]; i < column->end[q]; ++i)
            {
                unsigned token = queues.entry[q][i].compiledShapeToken & 0x7FFFu;
                unsigned base = p->session->resources->shapeTables.groupBase[(column->shape >> 8u) & 127u] + (column->shape & 255u);
                unsigned part = token - base;
                /* $7B4B shaft copies stop before crossing the fixed base.
                 * A newly sampled segment must not slide below it in between. */
                if (part > 0u && extent <= (int)(16u*part))
                    omit[q][i] = 1u;
                queues.entry[q][i].screenAddress = (uint16_t)(queues.entry[q][i].screenAddress + delta);
            }
    }
    for (unsigned q = 0u; q < RAST_DRAW_QUEUE_COUNT; ++q)
    {
        unsigned count = 0u;
        for (unsigned i = 0u; i < queues.countBytes[q] / 2u; ++i)
            if (!omit[q][i])
                queues.entry[q][count++] = queues.entry[q][i];
        queues.countBytes[q] = (uint16_t)(count * 2u);
    }
    shapes = p->frameShapes;
    shapes.captureQueues = NULL;
    shapes.captureUser = NULL;
    shapes.queues = &queues;
    shapes.restoreState = &restore;
    shapes.memory = &memory;
    if (Rastan_FrameShapesDraw(&shapes, 0u) != RASTAN_FRAME_SHAPES_OK)
        return 0;
    for (unsigned row = 24u; row < 184u; ++row)
        memcpy(output + 0x2000u + row * 160u + 16u, s->page + 0x2000u + row * 160u + 16u, 128u);
    return 1;
}

/* Existing endpoint and presentation tests retain the unmodified path. */
int CeimGS_PlayPresent(CeimGSPlay *p, unsigned fraction, uint8_t output[65536])
{
    return CeimGS_PlayPresentWater(p, fraction, 0, output);
}

static int advance_live_phase(CeimGSPlay *p, uint8_t phase)
{
    const uint16_t weapon = p->player.weaponSelector;
    const int16_t weaponTime = p->player.rawA8;
    const uint16_t liveHealth = p->player.life;
    const uint16_t liveRing = (uint16_t)p->player.ringState45E7;
    if (!CeimGS_LoadPhase(p->session->resources, phase))
    {
        fail(p, 20u, 0x0222CBu);
        return 0;
    }
    p->session->newGame.phaseIndex = phase;
    memory_write(0x022A2Du, phase, p);
    if (phase == 2u && !CeimGS_RequireShapeGroup(p->session->resources, 9u))
    {
        fail(p, 23u, 0x3297u);
        return 0;
    }
    memory_write(0x029D2Bu, 0x9B23u, p);
    if (!respawn_player(p))
        return 0;
    /* User-selected Windows policy: live travel retains health; the native
     * death/respawn owner still installs its original full-health reset. */
    p->session->newGame.playerHealth = liveHealth;
    p->session->newGame.ringTimer = liveRing;
    p->camera.mapWidthBytes = p->session->resources->stage.widthBytes;
    if (!enter_loaded_phase(p))
        return 0;
    /* A live section transition must not discard the collected weapon or
     * restart its remaining duration through the death-bootstrap reset. */
    set_weapon(weapon, p); p->player.rawA8 = weaponTime;
    ++p->respawns;
    return 1;
}

int CeimGS_PlaySkipSublevel(CeimGSPlay *p)
{
    /* Explicit host cheat: one phase only; no invented kill score/rewards. */
    if (p == NULL || p->error || p->demoActive || p->session->newGame.phaseIndex >= 11u ||
       p->outro != NULL || p->roundIntroActive || p->roundIntroPending || p->continueState.active || p->respawnWait)return 0;
    uint8_t next = (uint8_t)(p->session->newGame.phaseIndex + 1u);
    if (next % 3u == 0u)
    {
        p->session->newGame.phaseIndex = next;
        p->session->newGame.phaseAuxState = 0xFFFFu;
        p->roundIntroPending = 1;
        return 1;
    }
    return advance_live_phase(p, next);
}

int CeimGS_PlayFrame(CeimGSPlay *p, uint32_t keys)
{
    return CeimGS_PlayFrameElapsed(p, keys, CEIMGS_NOMINAL_FRAME_MS);
}

int CeimGS_PlayFrameElapsed(CeimGSPlay *p, uint32_t keys, unsigned elapsedMs)
{
    if (p == NULL || p->error != 0u)
        return 0;
    p->report.encounterInvoked=false; /* No stale result on non-gameplay frames. */
    p->scene.ropeCount = 0u;
    p->pendingColumnCount = 0u;
    p->pendingActorCount = 0u;
    memset(p->scene.playerFirst, 0, sizeof(p->scene.playerFirst));
    memset(p->scene.playerEnd, 0, sizeof(p->scene.playerEnd));
    if ((keys & RASTAN_WIN_KEY_INVULNERABILITY) != 0u &&
       (p->keys & RASTAN_WIN_KEY_INVULNERABILITY) == 0u)
        p->invulnerable = (uint8_t)(p->invulnerable == 0u);
    p->attackPressed = (uint8_t)((keys & RASTAN_WIN_KEY_ATTACK) != 0u && (p->keys & RASTAN_WIN_KEY_ATTACK) == 0u);
    p->keys = keys;
    if (p->outro != NULL)
    {
        int result = CeimGS_OutroStep(p->outro);
        if (result < 0)
        {
            fail(p, 24u, 0x0F0002u);
            return 0;
        }
        if (result > 0)
        {
            CeimGS_OutroDestroy(p->outro);
            p->outro = NULL;
            p->outroPlayed = 1u;
            p->roundIntroPending = 1u;
            p->session->resources->artE0[0xC035u] &= 0xE7u;
        }
        return 1;
    }
    if (p->roundIntroPending)
    {
        if (p->session->newGame.phaseIndex == 12u && !p->outroPlayed)
        {
            p->outro = CeimGS_OutroBegin(p->session);
            if (p->outro == NULL)
            {
                fail(p, 24u, 0x0F0002u);
                return 0;
            }
            p->roundIntroPending=0u;++p->respawns; /* Restart audio at END's $0F:0F6F. */
            return 1;
        }
        return begin_round_intro(p);
    }
    if (p->roundIntroActive)
    {
        /* $23F8 waits for negative audio state, then $1ED6 delays 120/60 s.
         * No gameplay, input dispatch or actor timer advances on this screen. */
        if (!p->roundIntroAudioDone)
            return 1;
        if (++p->roundIntroDelay < 59u)
            return 1;
        if (p->session->newGame.phaseIndex == 12u)
        {
            /* The phase-12 retail picture/story is terminal: do not index a
             * gameplay checkpoint table or rebuild a nonexistent phase. */
            p->roundIntroActive = 0; p->session->audioSequenceOverride = 0u;
            p->gameCompletePending = 1u;
            return 1;
        }
        const uint16_t weapon = p->player.weaponSelector;
        const int16_t weaponTime = p->player.rawA8;
        const uint16_t liveHealth = p->player.life;
        const uint16_t liveRing = (uint16_t)p->player.ringState45E7;
        p->roundIntroActive = 0;
        p->session->audioSequenceOverride = 0u;
        memory_write(0x022A2Du, p->session->newGame.phaseIndex, p);
        memory_write(0x029D2Bu, 0x9B23u, p);
        if (!respawn_player(p))
            return 0;
        /* User-selected Windows policy: live travel retains health; the native
         * death/respawn owner still installs its original full-health reset. */
        p->session->newGame.playerHealth = liveHealth;
        p->session->newGame.ringTimer = liveRing;
        p->camera.mapWidthBytes = p->session->resources->stage.widthBytes;
        if (!enter_loaded_phase(p))
            return 0;
        set_weapon(weapon, p);
        p->player.rawA8 = weaponTime;
        ++p->respawns;
    }
    /* Released $7148/$76C1 compare X with $0FE8 (advance on carry);
     * $7F24/$7F89 compare with $0320 (advance on carry clear). Each next
     * phase installs its authored checkpoint, map, palette and activation. */
    if ((p->session->newGame.phaseIndex == 0u && memory_read(0x029D2Bu, p) == 0x7148u && p->player.posX >= 0x0FE8u) ||
       (p->session->newGame.phaseIndex == 1u && memory_read(0x029D2Bu, p) == 0x7F24u && p->player.posX < 0x0320u) ||
       (p->session->newGame.phaseIndex == 3u && memory_read(0x029D2Bu, p) == 0x76C1u && p->player.posX >= 0x0FE8u) ||
       (p->session->newGame.phaseIndex == 4u && memory_read(0x029D2Bu, p) == 0x7F89u && p->player.posX < 0x0320u) ||
       (p->session->newGame.phaseIndex == 6u && memory_read(0x029D2Bu, p) == 0x7BFCu && p->player.posX >= 0x0FE8u) ||
       (p->session->newGame.phaseIndex == 7u && memory_read(0x029D2Bu, p) == 0x8001u && p->player.posX < 0x0220u) ||
       (p->session->newGame.phaseIndex == 9u && memory_read(0x029D2Bu, p) == 0x8079u && p->player.posX >= 0x0FA8u) ||
       (p->session->newGame.phaseIndex == 10u && memory_read(0x029D2Bu, p) == 0x81BCu && p->player.posX >= 0x0500u)) {
        if (!advance_live_phase(p, (uint8_t)(p->session->newGame.phaseIndex + 1u)))
            return 0;
    }
    /* Outdoor and fortress encounter constructors use the retail FLG classes.
     * The original supervisor owns the once-per-frame $3DE7 invocation. */
    p->hooks.encounterState = NULL; p->hooks.encounterFrame = NULL; p->hooks.encounterContext = NULL;
    if (p->session->newGame.phaseIndex <= 1u || p->session->newGame.phaseIndex == 3u ||
       p->session->newGame.phaseIndex == 4u || p->session->newGame.phaseIndex == 6u || p->session->newGame.phaseIndex == 7u || p->session->newGame.phaseIndex == 9u || p->session->newGame.phaseIndex == 10u) {
        p->encounterFrame.mapWidthBytes = p->session->resources->stage.widthBytes;
        p->encounterFrame.mapHeightRows = p->session->resources->stage.heightCells;
        p->hooks.encounterState = &p->encounterState;
        p->hooks.encounterFrame = &p->encounterFrame;
        p->hooks.encounterContext = &p->encounterContext;
    }
    if (p->continueState.active)
    {
        RastanContinuePromptServices services = continue_services(p);
        RastanContinueStepResult result = Rastan_ContinueStep(&p->continueState, &services);
        if (result == RAST_CONTINUE_PENDING)
            return p->error == 0u;
        memory_write(0xE0C035u, p->continueState.c035, p);
        if (result == RAST_CONTINUE_ACCEPTED)
        {
            int16_t reserves = (int16_t)p->engine.reserveLives;
            if (!Rastan_AcceptContinue(&reserves, &p->engine.credits))
            {
                fail(p, 19u, 0x02193Cu);
                return 0;
            }
            p->engine.reserveLives = (uint16_t)reserves;
            return begin_respawn(p, false);
        }
        p->engine.credits = 0u;
        p->gameOverPending = 1u;
        return 1;
    }
    if (p->respawnWait != 0u)
    {
        if (elapsedMs < p->respawnWait)
        {
            p->respawnWait = (uint16_t)(p->respawnWait - elapsedMs);
            return 1;
        }
        p->respawnWait = 0u;
        return finish_respawn(p);
    }
    if (Rastan_SessionPrepare(&p->engine, &p->hooks) != RASTAN_SESSION_POLL_PC)
    {
        fail(p, 9u, 0x02017Du);
        return 0;
    }
    p->viewEvents.viewX = p->camera.virtualX;
    p->viewEvents.viewY = p->camera.virtualY;
    p->viewEvents.rawDp44 = (uint16_t)(p->engine.frameCounter + 1u);
    p->pestWave.viewX = p->camera.virtualX;
    p->pestWave.viewY = p->camera.virtualY;
    memset(&p->pestResult, 0, sizeof(p->pestResult));
    p->engine.world2E81 = p->player.posX;
    Rastan_SessionBeginPoll(&p->engine);
    Rastan_SessionPreFrame(&p->engine, &p->hooks);
    if (p->pestResult.spawnAttempts != 0u)
        ++p->stallWaves;
    p->frameShapes.frameCounter = p->engine.frameCounter;
    p->engine.world2E81 = p->player.posX;
    p->session->health.health = p->player.life;
    p->session->health.scoreboard.activeScoreLo = (uint16_t)p->score.score;
    p->session->health.scoreboard.activeScoreHi = (uint16_t)(p->score.score >> 16u);
    /* A terminal route can return before $359D; never replay the previous
     * frame's pulse request (or stale status writes) at that boundary. */
    memset(&p->healthOutput, 0, sizeof(p->healthOutput));
    p->nextPc = Rastan_SessionRunFrameAndRoutePresented(&p->engine, &p->hooks, &p->presentation, &p->report);
    publish_status(p);
    if (!p->report.pipelineInvoked || p->report.pipelineResult != RASTAN_PLAYER_PIPELINE_OK)
        fail(p, 10u, (uint32_t)p->report.pipelineResult);
    if (p->nextPc == RASTAN_SESSION_HIGHLEVEL_PC && p->error == 0u)
    {
        if (p->demoActive)
        {
            p->demoEnded = 1u;
            return 1;
        }
        return begin_respawn(p, true);
    }
    if (p->nextPc != RASTAN_SESSION_PREP_PC)
        fail(p, 11u, p->nextPc);
    return p->error == 0u && p->session->memoryErrors == 0u;
}

void CeimGS_PlayDestroy(CeimGSPlay *p) { if (p != NULL)CeimGS_OutroDestroy(p->outro); free(p); }

