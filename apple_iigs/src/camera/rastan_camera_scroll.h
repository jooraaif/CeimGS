/*
 CeimGS - Camera scrolling interface

 Types and declarations for camera scrolling.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_CAMERA_SCROLL_H
#define RASTAN_CAMERA_SCROLL_H

#include <stdbool.h>
#include <stdint.h>

#include "rastan_scroll_dispatch.h"

#define RASTAN_CAMERA_ENTRY_ADDR          0x03C867u
#define RASTAN_CAMERA_COMMON_TAIL_ADDR    0x03CA37u
#define RASTAN_CAMERA_CHKRIGHT_ADDR       0x03CC02u
#define RASTAN_CAMERA_CHKLEFT_ADDR        0x03CC2Eu
#define RASTAN_CAMERA_CHKUP_ADDR          0x03CC57u
#define RASTAN_CAMERA_CHKDOWN_ADDR        0x03CC80u
#define RASTAN_CAMERA_UPDATEV4_ADDR       0x03CCD1u
#define RASTAN_CAMERA_UPDATEV2_ADDR       0x03CFA9u
#define RASTAN_CAMERA_UPDATEH_ADDR        0x03E712u
#define RASTAN_CAMERA_YOFFSET_TABLE_ADDR  0x021634u

#define RASTAN_CAMERA_MAX_WRITES 3u
#define RASTAN_CAMERA_MAX_EDGE_CALLS 2u

typedef enum RastanCameraInternalCode
{
    RASTAN_CAMERA_NONE = 0x00,
    RASTAN_CAMERA_RIGHT = 0x02,
    RASTAN_CAMERA_LEFT = 0x04,
    RASTAN_CAMERA_UP = 0x06,
    RASTAN_CAMERA_UPRIGHT = 0x08,
    RASTAN_CAMERA_UPLEFT = 0x0A,
    RASTAN_CAMERA_DOWN = 0x0C,
    RASTAN_CAMERA_DOWNRIGHT = 0x0E,
    RASTAN_CAMERA_DOWNLEFT = 0x10
} RastanCameraInternalCode;

typedef struct RastanCameraInput
{
    uint16_t playerX;
    uint16_t playerY;
    uint16_t oldPlayerX;
    uint16_t oldPlayerY;
    uint16_t virtualX;
    uint16_t virtualY;

    /*
     * Shipping CHK* carry result: true means scrolling is blocked.
     * Pass 36 reconstructs the exact probes in rastan_camera_blockers.c.
     */
    bool blockLeft;
    bool blockRight;
    bool blockUp;
    bool blockDown;
} RastanCameraInput;

typedef struct RastanCameraWordWrite
{
    uint32_t address;
    uint16_t value;
} RastanCameraWordWrite;

typedef struct RastanCameraEdgeCall
{
    uint32_t targetAddress;
    uint16_t a;
    uint16_t x;
    uint16_t y;
    uint16_t lineCount;
} RastanCameraEdgeCall;

typedef struct RastanCameraPlan
{
    RastanCameraInternalCode internalCode;
    uint16_t normalizedDeltaX;
    uint16_t deltaY;
    uint16_t ySizeBytes;

    bool writesScrollType;
    uint16_t scrollType;

    RastanCameraWordWrite writes[RASTAN_CAMERA_MAX_WRITES];
    uint8_t writeCount;

    RastanCameraEdgeCall edgeCalls[RASTAN_CAMERA_MAX_EDGE_CALLS];
    uint8_t edgeCallCount;

    uint16_t newVirtualX;
    uint16_t newVirtualY;

    /*
     * $03:CA37 tail bookkeeping/integrity work is reconstructed separately
     * by rastan_integrity_checker.c (Pass 35).
     */
    uint32_t commonTailAddress;
    uint16_t tailOldPlayerX;
    uint16_t tailOldPlayerY;
} RastanCameraPlan;

/*
 * Shipping semantic planner for RASTAN2 $03:C867..$03:CC01.  Execution
 * continues through the separately reconstructed Pass-35 post-camera tail.
 */
bool Rastan_CameraScrollPlan(const RastanCameraInput *in,
                                  RastanCameraPlan *outPlan);

#endif
