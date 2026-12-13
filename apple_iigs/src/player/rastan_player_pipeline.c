/*
 CeimGS - Player frame pipeline

 Coordinate native player update stages and associated services.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_pipeline_observer_internal.h"

#include <stddef.h>

static const uint16_t kRetailScrollTargets[RASTAN_PLAYER_SCROLL_COUNT] = {
    0x6D1Fu, 0x42D5u, 0x5527u, 0x6787u, 0x6D1Fu,
    0x4BFBu, 0x5E55u, 0x728Fu, 0x7779u, 0x7C8Bu,
    0x8175u, 0x8687u, 0x8B6Cu, 0x9078u, 0x955Du
};

static const uint16_t kRetailOffsetTable[RASTAN_PLAYER_SCROLL_COUNT] = {
    0x0000u, 0xFFFEu, 0x0002u, 0xFC40u, 0x0118u,
    0xFFFCu, 0x0004u, 0x0008u, 0x0008u, 0x0008u,
    0x0008u, 0x0008u, 0x0008u, 0x0008u, 0x0008u
};

static const uint16_t kRetailSizeTable[RASTAN_PLAYER_SCROLL_COUNT] = {
    0x0000u, 0x0000u, 0x0000u, 0x0008u, 0x0008u,
    0x0000u, 0x0000u, 0x0008u, 0x0008u, 0x0008u,
    0x0008u, 0x0008u, 0x0008u, 0x0008u, 0x0008u
};

/*
 * Pass251 integration bridge: Pass170 models the retail MOVERASTAN controller
 * in a typed state object, while Pass162 consumes the same released player
 * lanes through permanent DCB slot zero.  In shipping these are not separate
 * stores: $2BB1/$2C29/$2CA1/$2D19/$2D91/$2E09/$2E81/$2EF9 and the
 * player-local $2FE9/$30D9/$3151/$31C9 lanes are one resident record.
 *
 * Keep the host structures separate for ABI compatibility, but synchronize
 * them at the exact frame boundary where retail has already returned from
 * MOVERASTAN and is about to enter the snapshot/DODCBS phase.  After DODCBS,
 * import the same lanes so renderer-owned STEP/ACTION updates are visible to
 * the next controller frame.  Focused component tests may omit permanent
 * slot zero; the commercial bootstrap always installs it.
 */
static int player_slot0_live(void)
{
    if (Rastan_DcbHighWaterCount() == 0u)
        return 0;
    return Rastan_DcbRead(0u).type == 0u;
}

static void player_move_publish_slot0(const RastanPlayerMoveState *move)
{
    RastanDcbView player;

    if (move == NULL || !player_slot0_live())
        return;

    player = Rastan_DcbRead(0u);
    player.life = move->life;
    player.action1 = move->action1;
    player.action2 = move->action2;
    player.step1 = move->step1;
    player.step2 = move->step2;
    player.face = move->face;
    player.x = (int16_t)move->posX;
    player.y = (int16_t)move->posY;
    player.xtra1 = move->weaponSelector;       /* $2FE9 */
    player.xtra3 = move->raw30D9;              /* $30D9 */
    player.xtra4 = (uint16_t)move->horizontalMomentum; /* $3151 */
    player.xtra5 = move->saved31C9;             /* $31C9 */
    Rastan_DcbWrite(0u, &player);
}

static void player_slot0_import_move(RastanPlayerMoveState *move)
{
    RastanDcbView player;

    if (move == NULL || !player_slot0_live())
        return;

    player = Rastan_DcbRead(0u);
    move->life = player.life;
    move->action1 = player.action1;
    move->action2 = player.action2;
    move->step1 = player.step1;
    move->step2 = player.step2;
    move->face = player.face;
    move->posX = (uint16_t)player.x;
    move->posY = (uint16_t)player.y;
    move->weaponSelector = player.xtra1;
    move->raw30D9 = player.xtra3;
    move->horizontalMomentum = (int16_t)player.xtra4;
    move->saved31C9 = player.xtra5;
}

static int scroll_index(uint16_t scrollType, uint16_t *index)
{
    if ((scrollType & 1u) != 0u || scrollType > RASTAN_PLAYER_SCROLL_CODE_MAX)
    {
        return 0;
    }
    *index = (uint16_t)(scrollType >> 1);
    return 1;
}

void Rastan_PlayerPipelineInitRetailState(RastanPlayerPipelineState *state)
{
    uint16_t i;
    if (state == NULL)
    {
        return;
    }

    state->scrollOffset = 0u;
    state->scrollType = 0u;
    state->patchedScrollTarget = 0u;
    for (i = 0u; i < RASTAN_PLAYER_SCROLL_COUNT; ++i)
    {
        state->offsetTable[i] = kRetailOffsetTable[i];
        state->sizeTable[i] = kRetailSizeTable[i];
    }
}

uint16_t Rastan_PlayerPipelineScrollTarget(uint16_t scrollType)
{
    uint16_t index;
    if (!scroll_index(scrollType, &index))
    {
        return 0u;
    }
    return kRetailScrollTargets[index];
}

RastanPlayerPipelineResult Rastan_PlayerPipelineRunInternal(
    RastanPlayerPipelineState *state,
    const RastanPlayerPipelineServices *services,
    const RastanPipelineObserverInternal *observer)
{
    uint16_t initialIndex;
    uint16_t finalIndex;
    uint16_t selectedTarget;
    uint16_t size;

    if (state == NULL || services == NULL)
    {
        return RASTAN_PLAYER_PIPELINE_INVALID_ARGUMENT;
    }
    if (services->playerMoveState == NULL ||
        services->playerMoveServices == NULL ||
        services->fireSwordSnapshotState == NULL ||
        services->dcbDispatch == NULL ||
        services->frameShapesState == NULL ||
        services->scrollCopyState == NULL) {
        return RASTAN_PLAYER_PIPELINE_MISSING_SERVICE;
    }

    /* Opt-in host preflight runs before the first retail gameplay mutation.
     * The legacy pipeline object never depends on the optional viewport TU. */
    if (observer != NULL)
    {
        if (observer->preflight == NULL || observer->publish == NULL ||
            observer->preflight(services, observer->context) !=
                RASTAN_PLAYER_PIPELINE_OK)
            return (RastanPlayerPipelineResult)RASTAN_PIPELINE_HOST_PRESENTATION_UNAVAILABLE;
    }

    /* $0332 JSR $8B9E. Pass311 makes the closed Pass170 owner mandatory.
     * The historical whole-stage moveRastan callback remains ABI/history only
     * and is never selected by the commercial executor. */
    {
        RastanPlayerMoveResult moveResult = Rastan_PlayerMoveStep(
            services->playerMoveState, services->playerMoveServices,
            state->offsetTable, state->sizeTable);
        if (moveResult != RASTAN_PLAYER_MOVE_OK)
            return RASTAN_PLAYER_PIPELINE_MOVE_FAILED;
        player_move_publish_slot0(services->playerMoveState);
        state->scrollType = services->playerMoveState->scrollType;
    }

    /* $0335..$0343: freeze OFFTABLE and the self-patched bank-$03 target. */
    if (!scroll_index(state->scrollType, &initialIndex))
    {
        return RASTAN_PLAYER_PIPELINE_INVALID_SCROLL_TYPE;
    }
    state->scrollOffset = state->offsetTable[initialIndex];
    selectedTarget = kRetailScrollTargets[initialIndex];
    state->patchedScrollTarget = selectedTarget;

    /* $0344..$034F: exact object/render order plus shipped BACKGRND no-op. */
    /* Pass171: retail $02:33BC is a mandatory typed stage. The historical
     * whole-stage callback remains in the public service struct only for ABI
     * compatibility and is never selected by this commercial executor. */
    if (Rastan_FireSwordSnapshotBuild(services->fireSwordSnapshotState) !=
        RASTAN_FIRE_SNAPSHOT_OK) {
        return RASTAN_PLAYER_PIPELINE_SNAPSHOT_FAILED;
    }
    /* Pass172: retail $02:33F1 is a mandatory typed DODCBS stage. The
     * historical whole-stage callback is ABI-only and never selected here. */
    Rastan_DcbDispatchScan(services->dcbDispatch, services->dcbDispatchUser);
    player_slot0_import_move(services->playerMoveState);
    /* Pass173: the Pass157 frame-shape owner is mandatory for the commercial
     * frame. Historical DRAWDCBS/RESTORE callbacks are ABI-only and are never
     * selected by this executor. */
    if (Rastan_FrameShapesDraw(services->frameShapesState, state->scrollOffset) !=
        RASTAN_FRAME_SHAPES_OK) {
        return RASTAN_PLAYER_PIPELINE_DRAW_FAILED;
    }
    /* $034D JSR $2A17. Pass160 proves retail $2A17 is a one-byte RTS,
     * so the portable equivalent intentionally performs no host action here. */

    /* $0350 reloads $2A33. Do not reuse initialIndex here. */
    if (!scroll_index(state->scrollType, &finalIndex))
    {
        return RASTAN_PLAYER_PIPELINE_INVALID_SCROLL_TYPE;
    }
    size = state->sizeTable[finalIndex];

    /* $0356 bank byte is fixed $03; selectedTarget models the patched low word.
     * Pass174: the Pass156 RASTAN2 copy owner is mandatory in the commercial
     * frame. The historical host callback is ABI-only and never selected. */
    if (Rastan_ScrollCopyExecute(services->scrollCopyState, selectedTarget, size) !=
        RASTAN_SCROLL_COPY_OK) {
        state->patchedScrollTarget = 0u;
        return RASTAN_PLAYER_PIPELINE_SCROLL_COPY_FAILED;
    }

    /* $035A clears the patched operand before $035D RESTORE. */
    state->patchedScrollTarget = 0u;
    {
        int published = 1;
        RastanFrameShapesStatus restoreResult;

        /* The optional host callback observes the live screen before undo. */
        if (observer != NULL)
            published = observer->publish(observer->context);

        /* Do not skip real typed RESTORE solely because presentation failed. */
        restoreResult = Rastan_FrameShapesRestore(
            services->frameShapesState, state->scrollOffset);
        if (observer != NULL && observer->recordRestore != NULL)
            observer->recordRestore(restoreResult, observer->context);

        if (!published && restoreResult != RASTAN_FRAME_SHAPES_OK)
            return (RastanPlayerPipelineResult)RASTAN_PIPELINE_HOST_PUBLICATION_AND_RESTORE_FAILED;
        if (!published)
            return (RastanPlayerPipelineResult)RASTAN_PIPELINE_HOST_PUBLICATION_FAILED;
        if (restoreResult != RASTAN_FRAME_SHAPES_OK)
            return RASTAN_PLAYER_PIPELINE_RESTORE_FAILED;
    }

    return RASTAN_PLAYER_PIPELINE_OK;
}

/* Historical API and structure ABI: no observer fields are read from services. */
RastanPlayerPipelineResult Rastan_PlayerPipelineRun(
    RastanPlayerPipelineState *state,
    const RastanPlayerPipelineServices *services)
{
    return Rastan_PlayerPipelineRunInternal(state, services, NULL);
}
