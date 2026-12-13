/*
 CeimGS - Equipment presentation interface

 Types and declarations for equipment presentation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_EQUIPMENT_ROLL_H
#define RASTAN_EQUIPMENT_ROLL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_EQUIPMENT_INITIAL_LINE_COUNT = 8,
    RASTAN_EQUIPMENT_FEED_LINE_COUNT = 39,
    RASTAN_EQUIPMENT_ICON_SLOT_COUNT = 17,
    RASTAN_EQUIPMENT_SCROLL_FRAMES_PER_GROUP = 9,
    RASTAN_EQUIPMENT_SCROLL_GROUP_COUNT = 40,
    RASTAN_EQUIPMENT_INITIAL_WAIT = 0x0078,
    RASTAN_EQUIPMENT_FRAME_WAIT = 0x0001,
    RASTAN_EQUIPMENT_FINAL_WAIT = 0x012C,
    RASTAN_EQUIPMENT_TEXT_X = 0x0024,
    RASTAN_EQUIPMENT_FEED_Y = 0x00B0,
    RASTAN_EQUIPMENT_SCROLL_OFFSET = 0xFF60,
    RASTAN_EQUIPMENT_C035_BITS = 0x0018
};

typedef struct RastanEquipmentTextLine
{
    uint16_t sourceAddress;
    uint16_t x;
    uint16_t y;
    const char *text;
} RastanEquipmentTextLine;

typedef struct RastanEquipmentIconFrame
{
    uint16_t animationSelectorBefore; /* shipping $2A5F: 0, 2 or 4 */
    uint16_t animationSelectorAfter;
    uint16_t x[RASTAN_EQUIPMENT_ICON_SLOT_COUNT];
    uint16_t y[RASTAN_EQUIPMENT_ICON_SLOT_COUNT];
    uint16_t shapeToken[RASTAN_EQUIPMENT_ICON_SLOT_COUNT];
} RastanEquipmentIconFrame;

typedef struct RastanEquipmentVideoPlan
{
    uint32_t shadowScbAddress;       /* $01:9DB0 */
    uint16_t shadowScbWordCount;     /* 4 words */
    uint16_t shadowScbWordValue;     /* $0202 */
    uint32_t paletteFirstSource;     /* $02:06A9 */
    uint32_t paletteFirstDest;       /* $E1:9E00 */
    uint16_t paletteFirstBytes;      /* 32 */
    uint32_t paletteSecondSource;    /* $02:21CB */
    uint32_t paletteSecondDest;      /* $E1:9E20 */
    uint16_t paletteSecondBytes;     /* 32 */
    uint32_t paletteOverrideAddress; /* $E1:9E24 */
    uint16_t paletteOverrideValue;   /* $0FF0 */
    uint32_t perFrameClearAddress;   /* $01:9310 */
    uint16_t perFrameClearBytes;     /* 128 */
} RastanEquipmentVideoPlan;

typedef struct RastanEquipmentRollState
{
    uint16_t rawE0C035;
    uint16_t animationSelector; /* $2A5F */
    uint16_t dp6E;
    uint16_t dp70;
    uint16_t scrollOffset;      /* $2A31 / Pass-33 SCROLOFF */
    uint16_t feedWordOffset;    /* self-owned $0D04 */
    uint32_t iconFrameCount;
    uint32_t scrollUpCount;
    uint32_t restoreCount;
    uint32_t drawQueueDrainCount;
    uint32_t clear9310Count;
    int aborted;
} RastanEquipmentRollState;

typedef int (*RastanEquipmentWaitFn)(uint16_t timeout, void *user);
typedef void (*RastanEquipmentVoidFn)(void *user);
typedef void (*RastanEquipmentWordFn)(uint16_t value, void *user);
typedef void (*RastanEquipmentTextFn)(const RastanEquipmentTextLine *line, void *user);
typedef void (*RastanEquipmentIconFn)(const RastanEquipmentIconFrame *frame,
                                            uint16_t dp6E,
                                            uint16_t dp70,
                                            void *user);
typedef void (*RastanEquipmentPaletteFn)(const RastanEquipmentVideoPlan *plan,
                                               void *user);

typedef struct RastanEquipmentRollHooks
{
    RastanEquipmentVoidFn clearPage297B;
    RastanEquipmentTextFn drawTextCFBB;
    RastanEquipmentIconFn submitIcons0FAD;
    RastanEquipmentVoidFn drawQueueDrain331B;
    RastanEquipmentWordFn fullBlit036D1F;
    RastanEquipmentVoidFn restore03ECCD;
    RastanEquipmentPaletteFn publishPalette;
    RastanEquipmentVoidFn clear019310;
    RastanEquipmentVoidFn syncE0C02E8D;
    RastanEquipmentWordFn scrollUp036787;
    RastanEquipmentWaitFn wait1EB0;
    void *user;
} RastanEquipmentRollHooks;

const RastanEquipmentTextLine *Rastan_EquipmentInitialLines(void);
const RastanEquipmentTextLine *Rastan_EquipmentFeedLines(void);
RastanEquipmentVideoPlan Rastan_EquipmentVideoPlan(void);

/* Build the exact 17-submit $02:0FAD shape frame. Returns 0 for invalid host input. */
int Rastan_EquipmentBuildIconFrame(uint16_t animationSelector,
                                        RastanEquipmentIconFrame *frame);

/*
 * Execute the released $02:0BEC presentation schedule at a portable backend boundary.
 * wait1EB0 returns nonzero for Carry set/input. Result: 1=Carry set/abort, 0=Carry clear,
 * -1=invalid host state. Raw renderer/SHR operations remain hooks.
 */
int Rastan_EquipmentRollRun(RastanEquipmentRollState *state,
                                 const RastanEquipmentRollHooks *hooks);

#ifdef __cplusplus
}
#endif

#endif
