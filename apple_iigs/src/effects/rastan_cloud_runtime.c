/*
 CeimGS - Cloud effect runtime

 Reconstruct cloud object state and animation behavior.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_cloud_runtime.h"

static const int16_t kFinalPuffYOffsets[6] = { 0, 0, 16, 32, 48, 64 };

const RastanCloudCollisionRaw g_rastanCloudCollisionRaw =
{
    0, 16, 0, 64, 0, RAST_CLOUD_DAMAGE
};

static void clear_draw(RastanCloudDrawList *draw)
{
    if (draw != 0)
        draw->count = 0;
}

static void add_puff(
    RastanCloudDrawList *draw,
    int16_t x, int16_t y, RastanShapeId shape)
{
    uint16_t n;
    if (draw == 0)
        return;
    n = draw->count;
    if (n >= 7u)
        return;
    draw->puff[n].x = x;
    draw->puff[n].y = y;
    draw->puff[n].shape = shape;
    draw->count = (uint16_t)(n + 1u);
}

static void draw_growth_phase(
    const RastanDcbView *cloud,
    RastanCloudDrawList *draw)
{
    uint16_t s = cloud->step1;
    int16_t y = (int16_t)(cloud->y + (int16_t)(s & 0x000Fu));
    RastanShapeId base = (RastanShapeId)cloud->xtra1;

    /* $7955 stores the nibble-adjusted scratch Y, but $7958 reloads
     * unadjusted DCB POSY for the first shape. Later puffs use scratch Y. */
    add_puff(draw, cloud->x, cloud->y, (RastanShapeId)(base + 6u));

    if (s >= 0x30u)
    {
        y = (int16_t)(y + 16);
        add_puff(draw, cloud->x, y, (RastanShapeId)(base + 1u));
    }
    if (s >= 0x20u)
    {
        y = (int16_t)(y + 16);
        add_puff(draw, cloud->x, y, (RastanShapeId)(base + 2u));
    }
    if (s >= 0x10u)
    {
        y = (int16_t)(y + 16);
        add_puff(draw, cloud->x, y, (RastanShapeId)(base + 3u));
    }

    add_puff(draw, cloud->x, y, (RastanShapeId)(base + 4u));
    add_puff(draw, cloud->x, (int16_t)(y + 16), (RastanShapeId)(base + 5u));
}

static void draw_final_phase(
    const RastanDcbView *cloud,
    RastanCloudDrawList *draw)
{
    uint16_t i;
    int16_t baseY = (int16_t)(cloud->y + (int16_t)cloud->step1);
    RastanShapeId base = (RastanShapeId)cloud->xtra1;

    /* Shipping loop runs table entries 5..0; output order is retained. */
    for (i = 6u; i != 0u; --i)
    {
        uint16_t j = (uint16_t)(i - 1u);
        add_puff(draw, cloud->x,
            (int16_t)(baseY + kFinalPuffYOffsets[j]),
            (RastanShapeId)(base + j));
    }
}

RastanCloudUpdateResult Rastan_CloudUpdate(
    RastanDcbView *cloud,
    uint16_t rngWord,
    int16_t scrollX,
    int16_t scrollY,
    RastanCloudDrawList *draw)
{
    RastanCloudUpdateResult out = { false, false };
    clear_draw(draw);

    switch (cloud->action1)
    {
    case 0x00:
        /* $791C: (RNG & 15) + 8, then Action1=$02. */
        cloud->step1 = (uint16_t)((rngWord & 0x000Fu) + 8u);
        cloud->action1 = 0x02u;
        break;

    case 0x02:
        /* $7935: unsigned countdown; transition occurs when it reaches zero. */
        cloud->step1 = (uint16_t)(cloud->step1 - 1u);
        if (cloud->step1 == 0u)
        {
            cloud->action1 = 0x04u;
            cloud->step1 = 1u;
        }
        break;

    case 0x04:
    {
        uint16_t next;
        draw_growth_phase(cloud, draw);

        next = (uint16_t)(cloud->step1 + 8u);
        cloud->step1 = next;
        if (next >= 0x40u)
        {
            /* CMP #$40 leaves carry set; SBC #$10 therefore subtracts 16. */
            cloud->step1 = (uint16_t)(next - 0x10u);
            cloud->action1 = 0x06u;

            /* $7A27..$7A44: CMP admits p>=scrollX, then SBC #$C0
             * explicitly branches to sound on unsigned borrow. */
            {
                uint16_t p = (uint16_t)((uint16_t)cloud->x + 32u);
                uint16_t s = (uint16_t)scrollX;
                if (p >= s && (p < 0x00C0u || (uint16_t)(p - 0x00C0u) < s))
                    out.transitionSound = true;
            }
        }
        break;
    }

    case 0x06:
    {
        uint32_t sum;
        uint16_t next;
        draw_final_phase(cloud, draw);

        sum = (uint32_t)cloud->step1 + 10u;
        next = (uint16_t)sum;
        cloud->step1 = next;

        /* $7A98 ADC POSY inherits carry from $7A92 ADC #10;
         * the intervening STEP1 store leaves carry unchanged. */
        if ((uint16_t)((uint32_t)(uint16_t)cloud->y + next + (sum >> 16)) >=
            (uint16_t)((uint16_t)scrollY + 0x00B0u))
            cloud->action1 = 0x00u;

        out.collisionActive = true;
        break;
    }

    default:
        /* Invalid Action1 is not assigned a guessed recovery path. */
        break;
    }

    return out;
}
