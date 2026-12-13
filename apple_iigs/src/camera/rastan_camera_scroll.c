/*
 CeimGS - Camera scrolling

 Reconstruct camera position updates and scrolling decisions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_camera_scroll.h"

#include <string.h>

static uint16_t AbsSignedDelta(int16_t v)
{
    if (v < 0)
        return (uint16_t)(0u - (uint16_t)v);
    return (uint16_t)v;
}

static uint16_t NormalizeHorizontal(uint16_t raw)
{
    /* Final $03:C8B7: raw < 3 -> 2, otherwise -> 4. */
    return (raw < 3u) ? 2u : 4u;
}

static uint32_t UpdateVAddress(uint16_t normalizedDeltaX)
{
    /* Final indirect helper table at $03:CBEC, indexed by X=2 or 4. */
    return (normalizedDeltaX == 2u)
        ? RASTAN_CAMERA_UPDATEV2_ADDR
        : RASTAN_CAMERA_UPDATEV4_ADDR;
}

static void AddWrite(RastanCameraPlan *p, uint32_t address, uint16_t value)
{
    if (p->writeCount < RASTAN_CAMERA_MAX_WRITES)
    {
        p->writes[p->writeCount].address = address;
        p->writes[p->writeCount].value = value;
        ++p->writeCount;
    }
}

static void AddEdge(RastanCameraPlan *p,
                    uint32_t target,
                    uint16_t a,
                    uint16_t x,
                    uint16_t y,
                    uint16_t lineCount)
{
    if (p->edgeCallCount < RASTAN_CAMERA_MAX_EDGE_CALLS)
    {
        RastanCameraEdgeCall *e = &p->edgeCalls[p->edgeCallCount++];
        e->targetAddress = target;
        e->a = a;
        e->x = x;
        e->y = y;
        e->lineCount = lineCount;
    }
}

/* Camera movement and screen-copy direction are opposite: moving the
 * viewport right/down requires moving existing screen content left/up.
 * Keep the two selector domains distinct, including the 2/4-byte cases. */
static uint16_t DiagonalPublicCode(RastanCameraInternalCode internalCode,
                                   uint16_t dx)
{
    switch (internalCode)
    {
        case RASTAN_CAMERA_UPRIGHT:
            return (dx == 2u) ? RASTAN_SCROLL_DOWNLEFT2
                              : RASTAN_SCROLL_DOWNLEFT4;
        case RASTAN_CAMERA_UPLEFT:
            return (dx == 2u) ? RASTAN_SCROLL_DOWNRIGHT2
                              : RASTAN_SCROLL_DOWNRIGHT4;
        case RASTAN_CAMERA_DOWNRIGHT:
            return (dx == 2u) ? RASTAN_SCROLL_UPLEFT2
                              : RASTAN_SCROLL_UPLEFT4;
        case RASTAN_CAMERA_DOWNLEFT:
            return (dx == 2u) ? RASTAN_SCROLL_UPRIGHT2
                              : RASTAN_SCROLL_UPRIGHT4;
        default:
            return RASTAN_SCROLL_BLIT;
    }
}

bool Rastan_CameraScrollPlan(const RastanCameraInput *in,
                                  RastanCameraPlan *p)
{
    int16_t signedDx;
    int16_t signedDy;
    uint16_t rawDx = 0u;
    uint16_t dx = 0u;
    uint16_t dy = 0u;
    uint16_t internal = 0u;
    uint16_t ySize = 0u;
    uint16_t vx;
    uint16_t vy;

    if (!in || !p)
        return false;

    memset(p, 0, sizeof(*p));
    p->newVirtualX = in->virtualX;
    p->newVirtualY = in->virtualY;
    p->commonTailAddress = RASTAN_CAMERA_COMMON_TAIL_ADDR;
    p->tailOldPlayerX = in->playerX;
    p->tailOldPlayerY = in->playerY;

    /* The original camera reacts to movement near asymmetric screen
     * margins, not to the player's absolute distance from the center.
     * Each axis can be blocked independently by the stage boundaries. */
    signedDx = (int16_t)(uint16_t)(in->playerX - in->oldPlayerX);
    if (signedDx < 0)
    {
        uint16_t edgeDistance = (uint16_t)(in->playerX - in->virtualX);
        rawDx = AbsSignedDelta(signedDx);
        if (edgeDistance < 32u && !in->blockLeft)
            internal = RASTAN_CAMERA_LEFT;
        else
            rawDx = 0u;
    }
    else if (signedDx > 0)
    {
        uint16_t edgeDistance = (uint16_t)((uint16_t)(in->virtualX + 128u) - in->playerX);
        rawDx = (uint16_t)signedDx;
        if (edgeDistance < 56u && !in->blockRight)
            internal = RASTAN_CAMERA_RIGHT;
        else
            rawDx = 0u;
    }

    if (rawDx != 0u)
        dx = NormalizeHorizontal(rawDx);

    signedDy = (int16_t)(uint16_t)(in->playerY - in->oldPlayerY);
    if (signedDy < 0)
    {
        uint16_t edgeDistance = (uint16_t)(in->playerY - in->virtualY);
        dy = AbsSignedDelta(signedDy);
        if (in->playerY >= in->virtualY && edgeDistance < 47u && !in->blockUp)
            internal = (uint16_t)(internal + RASTAN_CAMERA_UP);
        else
            dy = 0u;
    }
    else if (signedDy > 0)
    {
        uint16_t edgeDistance = (uint16_t)(in->playerY - in->virtualY);
        dy = (uint16_t)signedDy;
        if ((edgeDistance & 0x8000u) == 0u && edgeDistance >= 95u && !in->blockDown)
            internal = (uint16_t)(internal + RASTAN_CAMERA_DOWN);
        else
            dy = 0u;
    }

    /* $02:1634 is a 0x2000 + n*0xA0 Y-offset table; final SBC carry yields n*160. */
    ySize = (uint16_t)(dy * 160u);

    p->internalCode = (RastanCameraInternalCode)internal;
    p->normalizedDeltaX = dx;
    p->deltaY = dy;
    p->ySizeBytes = ySize;
    vx = in->virtualX;
    vy = in->virtualY;

    switch ((RastanCameraInternalCode)internal)
    {
        case RASTAN_CAMERA_NONE:
            break;

        case RASTAN_CAMERA_RIGHT:
        {
            uint16_t code = (dx == 2u) ? RASTAN_SCROLL_LEFT2
                                       : RASTAN_SCROLL_LEFT4;
            p->writesScrollType = true;
            p->scrollType = code;
            AddWrite(p, RASTAN_SCROLL_TYPE_ADDR, code);
            vx = (uint16_t)(vx + dx);
            AddEdge(p, UpdateVAddress(dx), 0x2F90u,
                    (uint16_t)(vx + 128u - dx), vy, 0u);
            break;
        }

        case RASTAN_CAMERA_LEFT:
        {
            uint16_t code = (dx == 2u) ? RASTAN_SCROLL_RIGHT2
                                       : RASTAN_SCROLL_RIGHT4;
            p->writesScrollType = true;
            p->scrollType = code;
            AddWrite(p, RASTAN_SCROLL_TYPE_ADDR, code);
            vx = (uint16_t)(vx - dx);
            AddEdge(p, UpdateVAddress(dx), (uint16_t)(0x2F10u - dx),
                    vx, vy, 0u);
            break;
        }

        case RASTAN_CAMERA_UP:
        {
            const uint16_t code = RASTAN_SCROLL_DOWN;
            p->writesScrollType = true;
            p->scrollType = code;
            AddWrite(p, RASTAN_SCROLL_TYPE_ADDR, code);
            AddWrite(p, RASTAN_SCROLL_SIZE_TABLE_ADDR + code, dy);
            AddWrite(p, RASTAN_SCROLL_OFFSET_TABLE_ADDR + code, ySize);
            vy = (uint16_t)(vy - dy);
            AddEdge(p, RASTAN_CAMERA_UPDATEH_ADDR,
                    (uint16_t)(0x2F8Fu - ySize),
                    (uint16_t)(vx + 128u), vy, dy);
            break;
        }

        case RASTAN_CAMERA_DOWN:
        {
            const uint16_t code = RASTAN_SCROLL_UP;
            p->writesScrollType = true;
            p->scrollType = code;
            AddWrite(p, RASTAN_SCROLL_TYPE_ADDR, code);
            AddWrite(p, RASTAN_SCROLL_SIZE_TABLE_ADDR + code, dy);
            AddWrite(p, RASTAN_SCROLL_OFFSET_TABLE_ADDR + code,
                     (uint16_t)(0u - ySize));
            vy = (uint16_t)(vy + dy);
            AddEdge(p, RASTAN_CAMERA_UPDATEH_ADDR, 0x938Fu,
                    (uint16_t)(vx + 128u),
                    (uint16_t)(vy + 160u - dy), dy);
            break;
        }

        case RASTAN_CAMERA_UPRIGHT:
        {
            uint16_t code = DiagonalPublicCode(p->internalCode, dx);
            p->writesScrollType = true;
            p->scrollType = code;
            AddWrite(p, RASTAN_SCROLL_TYPE_ADDR, code);
            AddWrite(p, RASTAN_SCROLL_SIZE_TABLE_ADDR + code, dy);
            AddWrite(p, RASTAN_SCROLL_OFFSET_TABLE_ADDR + code,
                     (uint16_t)(ySize - dx));
            vy = (uint16_t)(vy - dy);
            vx = (uint16_t)(vx + dx);
            AddEdge(p, RASTAN_CAMERA_UPDATEH_ADDR,
                    (uint16_t)(0x2F8Fu - ySize + dx),
                    (uint16_t)(vx + 128u), vy, dy);
            AddEdge(p, UpdateVAddress(dx),
                    (uint16_t)(0x2F90u - ySize),
                    (uint16_t)(vx + 128u - dx), vy, 0u);
            break;
        }

        case RASTAN_CAMERA_UPLEFT:
        {
            uint16_t code = DiagonalPublicCode(p->internalCode, dx);
            p->writesScrollType = true;
            p->scrollType = code;
            AddWrite(p, RASTAN_SCROLL_TYPE_ADDR, code);
            AddWrite(p, RASTAN_SCROLL_SIZE_TABLE_ADDR + code, dy);
            AddWrite(p, RASTAN_SCROLL_OFFSET_TABLE_ADDR + code,
                     (uint16_t)(ySize + dx));
            vy = (uint16_t)(vy - dy);
            vx = (uint16_t)(vx - dx);
            AddEdge(p, RASTAN_CAMERA_UPDATEH_ADDR,
                    (uint16_t)(0x2F8Fu - dx - ySize),
                    (uint16_t)(vx + 128u), vy, dy);
            AddEdge(p, UpdateVAddress(dx),
                    (uint16_t)(0x2F10u - dx - ySize),
                    vx, vy, 0u);
            break;
        }

        case RASTAN_CAMERA_DOWNRIGHT:
        {
            uint16_t code = DiagonalPublicCode(p->internalCode, dx);
            p->writesScrollType = true;
            p->scrollType = code;
            AddWrite(p, RASTAN_SCROLL_TYPE_ADDR, code);
            AddWrite(p, RASTAN_SCROLL_SIZE_TABLE_ADDR + code, dy);
            AddWrite(p, RASTAN_SCROLL_OFFSET_TABLE_ADDR + code,
                     (uint16_t)(0u - ySize - dx));
            AddEdge(p, RASTAN_CAMERA_UPDATEH_ADDR,
                    (uint16_t)(0x938Fu + dx),
                    (uint16_t)(vx + 128u + dx),
                    (uint16_t)(vy + 160u), dy);
            vy = (uint16_t)(vy + dy);
            vx = (uint16_t)(vx + dx);
            AddEdge(p, UpdateVAddress(dx),
                    (uint16_t)(0x2F90u + ySize),
                    (uint16_t)(vx + 128u - dx), vy, 0u);
            break;
        }

        case RASTAN_CAMERA_DOWNLEFT:
        {
            uint16_t code = DiagonalPublicCode(p->internalCode, dx);
            p->writesScrollType = true;
            p->scrollType = code;
            AddWrite(p, RASTAN_SCROLL_TYPE_ADDR, code);
            AddWrite(p, RASTAN_SCROLL_SIZE_TABLE_ADDR + code, dy);
            AddWrite(p, RASTAN_SCROLL_OFFSET_TABLE_ADDR + code,
                     (uint16_t)(dx - ySize));
            AddEdge(p, RASTAN_CAMERA_UPDATEH_ADDR,
                    (uint16_t)(0x938Fu - dx),
                    (uint16_t)(vx + 128u - dx),
                    (uint16_t)(vy + 160u), dy);
            vy = (uint16_t)(vy + dy);
            vx = (uint16_t)(vx - dx);
            AddEdge(p, UpdateVAddress(dx),
                    (uint16_t)(0x2F10u - dx + ySize),
                    vx, vy, 0u);
            break;
        }
    }

    p->newVirtualX = vx;
    p->newVirtualY = vy;
    return true;
}
