/*
 CeimGS - Attract mode control

 Reconstruct the native attract-mode state and demo control routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_attract_control.h"
#include "rastan_session_transition_request.h"
#include <string.h>
void Rastan_AttractControlSample(const RastanPlayerMoveState *p,
    const RastanTerrainMemory *terrain, uint16_t (*rng)(void *), void *user,
    bool inputObserved, uint16_t frameCounter, uint16_t *request,
    RastanPlayerMoveInputSample *out)
{
    uint16_t buttons = 0u;
    memset(out, 0, sizeof(*out));
    /* $9B9C-$9BBA: rightward paddle, two independent RNG calls, occasional
     * attack. Preserve call order: it shares the live game's RNG stream. */
    out->paddleHorizontal = 0x005Fu; out->paddleVertical = (uint16_t)(rng(user) & 31u);
    if ((rng(user) & 0xE000u) == 0u)
    {
        buttons = 0x8000u;
        out->paddleVertical = 0x0030u;
    }
    if (p->action1 != 0x0008u)
    {
        if (p->action1 == 0x001Au || p->action1 == 0x001Cu)
        {
            out->paddleVertical = 0u;
            buttons |= 0x4000u;
        }
        else
        {
            /* $9CF8 setup, $A2C9 with A=$8000, then $9BE0 jump table. */
            RastanTerrainProbeSetup setup;
            RastanTerrainPrimitiveOpsContext context;
            RastanTerrainProbeOps ops;
            RastanGroundClassResult ground;
            setup.anchorX = (int16_t)(p->posX + ((int16_t)p->face < 0 ? 8 : -8));
            setup.anchorY = (int16_t)p->posY;
            setup.raw50 = -14;
            setup.raw52 = 25;
            setup.raw54 = -2;
            setup.raw56 = 3;
            context.memory = *terrain;
            ops = Rastan_TerrainPrimitiveProbeOps(&context);
            ground = Rastan_ClassifyGroundA2C9(0x8000u, &setup, &ops);
            if (ground.a != 1u)
            {
                if (ground.a != 2u && ground.a != 4u)
                    out->paddleVertical = 0u;
                buttons |= 0x4000u;
            }
        }
    }
    out->buttonStatus = buttons;
    *request = Rastan_SessionTransitionAttractControlStep(*request, inputObserved, frameCounter);
}
