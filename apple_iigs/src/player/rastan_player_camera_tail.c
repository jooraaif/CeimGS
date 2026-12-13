/*
 CeimGS - Player camera update tail

 Reconstruct the native camera-related tail of the player update.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_camera_tail.h"

#include "rastan_camera_scroll.h"
#include "rastan_scroll_copy.h"

static bool RunNoEdgeCommon(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user,
    bool requireStationary)
{
    RastanPlayerCameraTailNoScrollState *tail =
        (RastanPlayerCameraTailNoScrollState *)user;
    RastanCameraInput input;
    RastanCameraPlan plan;
    RastanIntegrityStepResult integrityResult;

    (void)offsetTable;
    (void)sizeTable;

    if (!state || !offsetTable || !sizeTable || !tail ||
        !tail->integrityState || !tail->integrityReadWord)
        return false;

    if (requireStationary &&
        (state->posX != tail->oldPlayerX || state->posY != tail->oldPlayerY))
        return false;

    input.playerX = state->posX;
    input.playerY = state->posY;
    input.oldPlayerX = tail->oldPlayerX;
    input.oldPlayerY = tail->oldPlayerY;
    input.virtualX = tail->virtualX;
    input.virtualY = tail->virtualY;
    input.blockLeft = false;
    input.blockRight = false;
    input.blockUp = false;
    input.blockDown = false;

    if (!Rastan_CameraScrollPlan(&input, &plan))
        return false;

    /*
     * This owner covers only the exact Pass34 branch that reaches the common
     * tail without CHK* or UPDATEH/UPDATEV2/UPDATEV4 work.  A moving player
     * is valid here only when the retail planner itself still selects NONE.
     */
    if (plan.internalCode != RASTAN_CAMERA_NONE ||
        plan.writeCount != 0u || plan.edgeCallCount != 0u ||
        plan.writesScrollType)
        return false;

    /* $03:CA37 common-tail OLDRASTX/Y commit. */
    tail->oldPlayerX = plan.tailOldPlayerX;
    tail->oldPlayerY = plan.tailOldPlayerY;
    tail->virtualX = plan.newVirtualX;
    tail->virtualY = plan.newVirtualY;

    integrityResult = Rastan_IntegrityStep(
        tail->integrityState,
        tail->integrityReadWord,
        tail->integrityReadUser);
    tail->lastIntegrityResult = integrityResult;

    return integrityResult == RASTAN_INTEGRITY_IN_PROGRESS ||
           integrityResult == RASTAN_INTEGRITY_REGION_PASS;
}

bool Rastan_PlayerCameraTailRunNoScroll(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user)
{
    return RunNoEdgeCommon(state, offsetTable, sizeTable, user, true);
}

bool Rastan_PlayerCameraTailRunNoEdge(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user)
{
    return RunNoEdgeCommon(state, offsetTable, sizeTable, user, false);
}

static bool ApplyPlanWrites(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    const RastanCameraPlan *plan)
{
    uint8_t i;

    for (i = 0u; i < plan->writeCount; ++i)
    {
        const uint32_t address = plan->writes[i].address;
        const uint16_t value = plan->writes[i].value;

        if (address == RASTAN_SCROLL_TYPE_ADDR)
        {
            state->scrollType = value;
        }
        else if (address >= RASTAN_SCROLL_OFFSET_TABLE_ADDR &&
                   address <= RASTAN_SCROLL_OFFSET_TABLE_ADDR +
                              RASTAN_SCROLL_CODE_COUNT * 2u - 2u &&
                   ((address - RASTAN_SCROLL_OFFSET_TABLE_ADDR) & 1u) == 0u) {
            const uint16_t index =
                (uint16_t)((address - RASTAN_SCROLL_OFFSET_TABLE_ADDR) >> 1);
            if (index >= RASTAN_PLAYER_MOVE_SCROLL_COUNT)
                return false;
            offsetTable[index] = value;
        }
        else if (address >= RASTAN_SCROLL_SIZE_TABLE_ADDR &&
                   address <= RASTAN_SCROLL_SIZE_TABLE_ADDR +
                              RASTAN_SCROLL_CODE_COUNT * 2u - 2u &&
                   ((address - RASTAN_SCROLL_SIZE_TABLE_ADDR) & 1u) == 0u) {
            const uint16_t index =
                (uint16_t)((address - RASTAN_SCROLL_SIZE_TABLE_ADDR) >> 1);
            if (index >= RASTAN_PLAYER_MOVE_SCROLL_COUNT)
                return false;
            sizeTable[index] = value;
        }
        else
        {
            return false;
        }
    }

    return true;
}

bool Rastan_PlayerCameraTailRunVerticalEdge(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user)
{
    RastanPlayerCameraTailVerticalState *tail =
        (RastanPlayerCameraTailVerticalState *)user;
    RastanCameraInput input;
    RastanCameraPlan plan;
    RastanCameraBlockers blockers;
    RastanCameraEdgeCall edge;
    RastanUpdateHRequest update;
    RastanUpdateHResult updateResult;
    RastanIntegrityStepResult integrityResult;

    if (!state || !offsetTable || !sizeTable || !tail ||
        !tail->terrainMemory || !tail->terrainMemory->readWord24 ||
        tail->mapWidthBytes == 0u || !tail->updateHReadWord ||
        !tail->updateHWriteWord || !tail->integrityState ||
        !tail->integrityReadWord)
        return false;

    blockers = Rastan_CameraReadBlockers(
        tail->virtualX, tail->virtualY, tail->terrainMemory);

    input.playerX = state->posX;
    input.playerY = state->posY;
    input.oldPlayerX = tail->oldPlayerX;
    input.oldPlayerY = tail->oldPlayerY;
    input.virtualX = tail->virtualX;
    input.virtualY = tail->virtualY;
    input.blockLeft = blockers.left;
    input.blockRight = blockers.right;
    input.blockUp = blockers.up;
    input.blockDown = blockers.down;

    if (!Rastan_CameraScrollPlan(&input, &plan))
        return false;

    if ((plan.internalCode != RASTAN_CAMERA_UP &&
         plan.internalCode != RASTAN_CAMERA_DOWN) ||
        !plan.writesScrollType || plan.writeCount != 3u ||
        plan.edgeCallCount != 1u ||
        plan.edgeCalls[0].targetAddress != RASTAN_CAMERA_UPDATEH_ADDR ||
        plan.deltaY == 0u || plan.deltaY > RASTAN_SCROLL_COPY_MAX_VERTICAL)
        return false;

    if (!ApplyPlanWrites(state, offsetTable, sizeTable, &plan))
        return false;

    edge = plan.edgeCalls[0];
    update.stackAddress = edge.a;
    update.worldX = edge.x;
    update.worldY = edge.y;
    update.lineCount = edge.lineCount;
    update.mapWidthBytes = tail->mapWidthBytes;

    if (!Rastan_UpdateHExecute(
            &update,
            tail->updateHReadWord,
            tail->updateHWriteWord,
            tail->updateHUser,
            &updateResult))
        return false;

    tail->oldPlayerX = plan.tailOldPlayerX;
    tail->oldPlayerY = plan.tailOldPlayerY;
    tail->virtualX = plan.newVirtualX;
    tail->virtualY = plan.newVirtualY;
    tail->lastBlockers = blockers;
    tail->lastPlan = plan;
    tail->lastUpdateHResult = updateResult;

    integrityResult = Rastan_IntegrityStep(
        tail->integrityState,
        tail->integrityReadWord,
        tail->integrityReadUser);
    tail->lastIntegrityResult = integrityResult;

    return integrityResult == RASTAN_INTEGRITY_IN_PROGRESS ||
           integrityResult == RASTAN_INTEGRITY_REGION_PASS;
}

bool Rastan_PlayerCameraTailRunHorizontalEdge(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user)
{
    RastanPlayerCameraTailHorizontalState *tail =
        (RastanPlayerCameraTailHorizontalState *)user;
    RastanCameraInput input;
    RastanCameraPlan plan;
    RastanCameraBlockers blockers;
    RastanCameraEdgeCall edge;
    RastanUpdateVRequest update;
    RastanUpdateVResult updateResult;
    RastanIntegrityStepResult integrityResult;
    bool updateOk;

    if (!state || !offsetTable || !sizeTable || !tail ||
        !tail->terrainMemory || !tail->terrainMemory->readWord24 ||
        tail->mapWidthBytes == 0u || !tail->updateVReadWord ||
        !tail->updateVWriteWord || !tail->integrityState ||
        !tail->integrityReadWord)
        return false;

    blockers = Rastan_CameraReadBlockers(
        tail->virtualX, tail->virtualY, tail->terrainMemory);

    input.playerX = state->posX;
    input.playerY = state->posY;
    input.oldPlayerX = tail->oldPlayerX;
    input.oldPlayerY = tail->oldPlayerY;
    input.virtualX = tail->virtualX;
    input.virtualY = tail->virtualY;
    input.blockLeft = blockers.left;
    input.blockRight = blockers.right;
    input.blockUp = blockers.up;
    input.blockDown = blockers.down;

    if (!Rastan_CameraScrollPlan(&input, &plan))
        return false;

    if ((plan.internalCode != RASTAN_CAMERA_RIGHT &&
         plan.internalCode != RASTAN_CAMERA_LEFT) ||
        !plan.writesScrollType || plan.writeCount != 1u ||
        plan.edgeCallCount != 1u || plan.deltaY != 0u ||
        (plan.normalizedDeltaX != 2u && plan.normalizedDeltaX != 4u))
        return false;

    edge = plan.edgeCalls[0];
    if (edge.lineCount != 0u ||
        (edge.targetAddress != RASTAN_CAMERA_UPDATEV2_ADDR &&
         edge.targetAddress != RASTAN_CAMERA_UPDATEV4_ADDR))
        return false;

    if (!ApplyPlanWrites(state, offsetTable, sizeTable, &plan))
        return false;

    update.screenAddress = edge.a;
    update.worldX = edge.x;
    update.worldY = edge.y;
    update.mapWidthBytes = tail->mapWidthBytes;

    if (edge.targetAddress == RASTAN_CAMERA_UPDATEV2_ADDR)
    {
        updateOk = Rastan_UpdateV2Execute(
            &update, tail->updateVReadWord, tail->updateVWriteWord,
            tail->updateVUser, &updateResult);
    }
    else
    {
        updateOk = Rastan_UpdateV4Execute(
            &update, tail->updateVReadWord, tail->updateVWriteWord,
            tail->updateVUser, &updateResult);
    }
    if (!updateOk)
        return false;

    tail->oldPlayerX = plan.tailOldPlayerX;
    tail->oldPlayerY = plan.tailOldPlayerY;
    tail->virtualX = plan.newVirtualX;
    tail->virtualY = plan.newVirtualY;
    tail->lastBlockers = blockers;
    tail->lastPlan = plan;
    tail->lastUpdateVResult = updateResult;

    integrityResult = Rastan_IntegrityStep(
        tail->integrityState,
        tail->integrityReadWord,
        tail->integrityReadUser);
    tail->lastIntegrityResult = integrityResult;

    return integrityResult == RASTAN_INTEGRITY_IN_PROGRESS ||
           integrityResult == RASTAN_INTEGRITY_REGION_PASS;
}



bool Rastan_PlayerCameraTailRunDiagonalEdge(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user)
{
    RastanPlayerCameraTailDiagonalState *tail =
        (RastanPlayerCameraTailDiagonalState *)user;
    RastanCameraInput input;
    RastanCameraPlan plan;
    RastanCameraBlockers blockers;
    RastanCameraEdgeCall edgeH;
    RastanCameraEdgeCall edgeV;
    RastanUpdateHRequest updateH;
    RastanUpdateVRequest updateV;
    RastanUpdateHResult updateHResult;
    RastanUpdateVResult updateVResult;
    RastanIntegrityStepResult integrityResult;
    uint32_t expectedVTarget;
    bool updateVOk;

    if (!state || !offsetTable || !sizeTable || !tail ||
        !tail->terrainMemory || !tail->terrainMemory->readWord24 ||
        tail->mapWidthBytes == 0u || !tail->updateHReadWord ||
        !tail->updateHWriteWord || !tail->updateVReadWord ||
        !tail->updateVWriteWord || !tail->integrityState ||
        !tail->integrityReadWord)
        return false;

    blockers = Rastan_CameraReadBlockers(
        tail->virtualX, tail->virtualY, tail->terrainMemory);

    input.playerX = state->posX;
    input.playerY = state->posY;
    input.oldPlayerX = tail->oldPlayerX;
    input.oldPlayerY = tail->oldPlayerY;
    input.virtualX = tail->virtualX;
    input.virtualY = tail->virtualY;
    input.blockLeft = blockers.left;
    input.blockRight = blockers.right;
    input.blockUp = blockers.up;
    input.blockDown = blockers.down;

    if (!Rastan_CameraScrollPlan(&input, &plan))
        return false;

    if ((plan.internalCode != RASTAN_CAMERA_UPRIGHT &&
         plan.internalCode != RASTAN_CAMERA_UPLEFT &&
         plan.internalCode != RASTAN_CAMERA_DOWNRIGHT &&
         plan.internalCode != RASTAN_CAMERA_DOWNLEFT) ||
        !plan.writesScrollType || plan.writeCount != 3u ||
        plan.edgeCallCount != 2u || plan.deltaY == 0u ||
        plan.deltaY > RASTAN_SCROLL_COPY_MAX_VERTICAL ||
        (plan.normalizedDeltaX != 2u && plan.normalizedDeltaX != 4u))
        return false;

    edgeH = plan.edgeCalls[0];
    edgeV = plan.edgeCalls[1];
    expectedVTarget = plan.normalizedDeltaX == 2u
        ? RASTAN_CAMERA_UPDATEV2_ADDR
        : RASTAN_CAMERA_UPDATEV4_ADDR;

    /* Released diagonal bodies call UPDATEH first and UPDATEV second. */
    if (edgeH.targetAddress != RASTAN_CAMERA_UPDATEH_ADDR ||
        edgeH.lineCount != plan.deltaY || edgeV.lineCount != 0u ||
        edgeV.targetAddress != expectedVTarget)
        return false;

    if (!ApplyPlanWrites(state, offsetTable, sizeTable, &plan))
        return false;

    updateH.stackAddress = edgeH.a;
    updateH.worldX = edgeH.x;
    updateH.worldY = edgeH.y;
    updateH.lineCount = edgeH.lineCount;
    updateH.mapWidthBytes = tail->mapWidthBytes;
    if (!Rastan_UpdateHExecute(
            &updateH, tail->updateHReadWord, tail->updateHWriteWord,
            tail->updateHUser, &updateHResult))
        return false;

    updateV.screenAddress = edgeV.a;
    updateV.worldX = edgeV.x;
    updateV.worldY = edgeV.y;
    updateV.mapWidthBytes = tail->mapWidthBytes;
    if (edgeV.targetAddress == RASTAN_CAMERA_UPDATEV2_ADDR)
    {
        updateVOk = Rastan_UpdateV2Execute(
            &updateV, tail->updateVReadWord, tail->updateVWriteWord,
            tail->updateVUser, &updateVResult);
    }
    else
    {
        updateVOk = Rastan_UpdateV4Execute(
            &updateV, tail->updateVReadWord, tail->updateVWriteWord,
            tail->updateVUser, &updateVResult);
    }
    if (!updateVOk)
        return false;

    tail->oldPlayerX = plan.tailOldPlayerX;
    tail->oldPlayerY = plan.tailOldPlayerY;
    tail->virtualX = plan.newVirtualX;
    tail->virtualY = plan.newVirtualY;
    tail->lastBlockers = blockers;
    tail->lastPlan = plan;
    tail->lastUpdateHResult = updateHResult;
    tail->lastUpdateVResult = updateVResult;

    integrityResult = Rastan_IntegrityStep(
        tail->integrityState,
        tail->integrityReadWord,
        tail->integrityReadUser);
    tail->lastIntegrityResult = integrityResult;

    return integrityResult == RASTAN_INTEGRITY_IN_PROGRESS ||
           integrityResult == RASTAN_INTEGRITY_REGION_PASS;
}


static bool CompleteIntegrityOk(RastanIntegrityStepResult result)
{
    return result == RASTAN_INTEGRITY_IN_PROGRESS ||
           result == RASTAN_INTEGRITY_REGION_PASS;
}

bool Rastan_PlayerCameraTailRunComplete(
    RastanPlayerMoveState *state,
    uint16_t offsetTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    uint16_t sizeTable[RASTAN_PLAYER_MOVE_SCROLL_COUNT],
    void *user)
{
    RastanPlayerCameraTailCompleteState *tail =
        (RastanPlayerCameraTailCompleteState *)user;
    RastanCameraInput input;
    RastanCameraPlan optimisticPlan;
    RastanCameraPlan plan;
    RastanCameraBlockers blockers = { false, false, false, false };
    RastanIntegrityStepResult integrityResult;
    uint8_t i;

    if (!state || !offsetTable || !sizeTable || !tail ||
        !tail->integrityState || !tail->integrityReadWord)
        return false;

    tail->blockerReadPerformed = false;
    tail->updateHPerformed = false;
    tail->updateVPerformed = false;

    input.playerX = state->posX;
    input.playerY = state->posY;
    input.oldPlayerX = tail->oldPlayerX;
    input.oldPlayerY = tail->oldPlayerY;
    input.virtualX = tail->virtualX;
    input.virtualY = tail->virtualY;
    input.blockLeft = false;
    input.blockRight = false;
    input.blockUp = false;
    input.blockDown = false;

    if (!Rastan_CameraScrollPlan(&input, &optimisticPlan))
        return false;

    plan = optimisticPlan;
    if (optimisticPlan.internalCode != RASTAN_CAMERA_NONE)
    {
        if (!tail->terrainMemory || !tail->terrainMemory->readWord24 ||
            tail->mapWidthBytes == 0u)
            return false;

        blockers = Rastan_CameraReadBlockers(
            tail->virtualX, tail->virtualY, tail->terrainMemory);
        tail->blockerReadPerformed = true;
        input.blockLeft = blockers.left;
        input.blockRight = blockers.right;
        input.blockUp = blockers.up;
        input.blockDown = blockers.down;
        if (!Rastan_CameraScrollPlan(&input, &plan))
            return false;
    }

    if (plan.edgeCallCount > 2u || plan.writeCount > 3u)
        return false;
    if (!ApplyPlanWrites(state, offsetTable, sizeTable, &plan))
        return false;

    for (i = 0u; i < plan.edgeCallCount; ++i)
    {
        const RastanCameraEdgeCall edge = plan.edgeCalls[i];

        if (edge.targetAddress == RASTAN_CAMERA_UPDATEH_ADDR)
        {
            RastanUpdateHRequest update;
            RastanUpdateHResult result;
            if (!tail->updateHReadWord || !tail->updateHWriteWord ||
                edge.lineCount == 0u || edge.lineCount > RASTAN_SCROLL_COPY_MAX_VERTICAL)
                return false;
            update.stackAddress = edge.a;
            update.worldX = edge.x;
            update.worldY = edge.y;
            update.lineCount = edge.lineCount;
            update.mapWidthBytes = tail->mapWidthBytes;
            if (!Rastan_UpdateHExecute(
                    &update, tail->updateHReadWord, tail->updateHWriteWord,
                    tail->updateHUser, &result))
                return false;
            tail->lastUpdateHResult = result;
            tail->updateHPerformed = true;
        }
        else if (edge.targetAddress == RASTAN_CAMERA_UPDATEV2_ADDR ||
                   edge.targetAddress == RASTAN_CAMERA_UPDATEV4_ADDR) {
            RastanUpdateVRequest update;
            RastanUpdateVResult result;
            bool ok;
            if (!tail->updateVReadWord || !tail->updateVWriteWord ||
                edge.lineCount != 0u)
                return false;
            update.screenAddress = edge.a;
            update.worldX = edge.x;
            update.worldY = edge.y;
            update.mapWidthBytes = tail->mapWidthBytes;
            if (edge.targetAddress == RASTAN_CAMERA_UPDATEV2_ADDR)
            {
                ok = Rastan_UpdateV2Execute(
                    &update, tail->updateVReadWord, tail->updateVWriteWord,
                    tail->updateVUser, &result);
            }
            else
            {
                ok = Rastan_UpdateV4Execute(
                    &update, tail->updateVReadWord, tail->updateVWriteWord,
                    tail->updateVUser, &result);
            }
            if (!ok)
                return false;
            tail->lastUpdateVResult = result;
            tail->updateVPerformed = true;
        }
        else
        {
            return false;
        }
    }

    tail->oldPlayerX = plan.tailOldPlayerX;
    tail->oldPlayerY = plan.tailOldPlayerY;
    tail->virtualX = plan.newVirtualX;
    tail->virtualY = plan.newVirtualY;
    tail->lastBlockers = blockers;
    tail->lastPlan = plan;

    integrityResult = Rastan_IntegrityStep(
        tail->integrityState,
        tail->integrityReadWord,
        tail->integrityReadUser);
    tail->lastIntegrityResult = integrityResult;
    return CompleteIntegrityOk(integrityResult);
}

