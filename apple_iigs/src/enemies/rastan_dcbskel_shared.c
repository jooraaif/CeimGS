/*
 CeimGS - Shared DCBSKEL routines

 Common native operations for the DCBSKEL enemy family.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_dcbskel_shared.h"

/* $FD9C: indexed by a byte offset 0,2,4,6,8. */
static const uint16_t kRenderAccessoryA[5] = {
    0x1305, 0x1305, 0x1308, 0x1308, 0xFFFF
};

/* $FDA6: same selector. */
static const uint16_t kRenderAccessoryB[5] = {
    0x1306, 0x1307, 0x1309, 0x130A, 0x130B
};

/*
 * $FDB2: selector values used by the shared attack drawing path.
 * `$FDB0` itself is a mutable word holding the caller-selected main shape.
 */
static const uint16_t kAttackSelectorByFrame[9] = {
    4, 6, 8, 8, 8, 6, 4, 4, 4
};

RastanDcbskelWork Rastan_SkeletonBuildBodyWorkFE9C(
    const RastanDcbView *skel)
{
    RastanDcbskelWork w;

    w.anchorY = skel->y;
    w.face = skel->face;
    w.anchorX = (int16_t)(skel->x +
        (((int16_t)skel->xtra1 < 0) ? -8 : 8));

    w.raw52 = 26;
    w.raw50 = -15;
    w.raw54 = -2;
    w.raw56 = 3;
    return w;
}

RastanDcbskelWork Rastan_SkeletonBuildClearanceWorkFF84(
    const RastanDcbView *skel)
{
    RastanDcbskelWork w;

    w.anchorY = skel->y;
    w.anchorX = skel->x;
    w.face = skel->face;

    w.raw52 = 25;
    w.raw50 = -14;
    w.raw54 = -2;
    w.raw56 = 3;
    return w;
}

RastanSkeletonRenderPlan Rastan_SkeletonBuildRenderPlanFD53(
    uint16_t mainShape,
    uint16_t face,
    uint16_t selectorByteOffset)
{
    RastanSkeletonRenderPlan p = {{0, 0, 0}, 0};
    uint16_t i;
    uint16_t shapeA;

    /*
     * Shipping helper uses Y directly as a byte offset into word tables.
     * Valid callers use 0,2,4,6,8.
     */
    if ((selectorByteOffset & 1u) != 0u || selectorByteOffset > 8u)
        return p;

    i = selectorByteOffset >> 1;

    p.shape[p.count++] = (uint16_t)(mainShape | face);

    shapeA = kRenderAccessoryA[i];
    if ((int16_t)shapeA >= 0)
        p.shape[p.count++] = (uint16_t)(shapeA | face);

    p.shape[p.count++] = (uint16_t)(kRenderAccessoryB[i] | face);
    return p;
}

uint16_t Rastan_SkeletonSelectorForAttackFrame(uint16_t frame)
{
    if (frame >= 9u)
        return 0;
    return kAttackSelectorByFrame[frame];
}

RastanSkeletonPostHitDecision Rastan_SkeletonPostHitFFAB(
    RastanDcbView *skel,
    uint16_t rngWord,
    uint16_t rawDp06)
{
    /*
     * $FFAB always performs JSL $03:01B1 with the fixed raw tuple
     * X=$C0C0, Y=$8001, A=$7024 before this decision logic.
     * Pass 51 resolves this tuple as shared resident-wave DOC service $03:01B1.
     * The helper retains the raw tuple; a host scheduler may bind the common
     * Rastan_WaveSfxRawDcbCallback service owner.
     *
     * Caller-visible carry contract:
     *   CLC -> continue current attack
     *   SEC -> caller jumps to $FD1E sink-entry
     */
    if (skel->action1 >= 3u)
        return RAST_SKEL_POST_HIT_CONTINUE_ATTACK;

    if (skel->action2 >= 3u)
        return RAST_SKEL_POST_HIT_CONTINUE_ATTACK;

    if ((rngWord & 1u) == 0u)
        return RAST_SKEL_POST_HIT_CONTINUE_ATTACK;

    if (skel->action2 != rawDp06)
        return RAST_SKEL_POST_HIT_CONTINUE_ATTACK;

    skel->y = (int16_t)(skel->y - 9);
    return RAST_SKEL_POST_HIT_ENTER_SINK;
}
