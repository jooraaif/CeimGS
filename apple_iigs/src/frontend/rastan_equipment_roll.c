/*
 CeimGS - Equipment presentation

 Reconstruct the original equipment display sequence.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_equipment_roll.h"

#include <stddef.h>
#include <string.h>

static const RastanEquipmentTextLine kInitial[RASTAN_EQUIPMENT_INITIAL_LINE_COUNT] = {
    {0x0D28u,0x0024u,0x0020u,"       AXE-INCREASES YOUR"},
    {0x0D42u,0x0024u,0x0030u,"           OFFENSIVE POWER."},
    {0x0D5Eu,0x0024u,0x0048u,"      MACE-EXTENDS YOUR"},
    {0x0D76u,0x0024u,0x0058u,"           OFFENSIVE RANGE."},
    {0x0D92u,0x0024u,0x0070u,"FIRE SWORD-INCREASES ATTACK"},
    {0x0DAEu,0x0024u,0x0080u,"           POWER WITH FIRE"},
    {0x0DC9u,0x0024u,0x0090u,"           BALLS."},
    {0x0DDBu,0x0024u,0x00A8u,"    SHIELD-REDUCES DAMAGE"}
};

#define B {0x0E45u,0x0024u,0x00B0u," "}
static const RastanEquipmentTextLine kFeed[RASTAN_EQUIPMENT_FEED_LINE_COUNT] = {
    {0x0E47u,0x0024u,0x00B0u,"           FROM ATTACKS."}, B, B,
    {0x0E60u,0x0024u,0x00B0u,"    MANTLE-REDUCES DAMAGE"}, B,
    {0x0E7Au,0x0024u,0x00B0u,"           FROM ENEMY"}, B,
    {0x0E90u,0x0024u,0x00B0u,"           CONTACT."}, B, B,
    {0x0EA4u,0x0024u,0x00B0u,"  ARMATURE-REDUCES ALL"}, B,
    {0x0EBBu,0x0024u,0x00B0u,"           DAMAGE BY HALF."}, B, B,
    {0x0ED6u,0x0024u,0x00B0u,"  MEDICINE-POWER INCREASE."}, B, B,
    {0x0EF1u,0x0024u,0x00B0u,"    POISON-POWER DECREASE."}, B, B,
    {0x0F0Cu,0x0024u,0x00B0u,"RAM'S HEAD-MAXIMUM POWER"}, B,
    {0x0F25u,0x0024u,0x00B0u,"           INCREASE."}, B, B,
    {0x0F3Au,0x0024u,0x00B0u,"     JEWEL-BONUS POINTS."}, B, B,
    {0x0F53u,0x0024u,0x00B0u,"      RING-WEAPON SPEED UP."}, B, B,
    {0x0F6Fu,0x0024u,0x00B0u,"       ROD-?"}, B, B,
    {0x0F7Cu,0x0024u,0x00B0u,"  NECKLACE-POINTS EARNED"}, B,
    {0x0F95u,0x0024u,0x00B0u,"           ARE DOUBLED."}, B
};
#undef B

static const uint16_t kX[RASTAN_EQUIPMENT_ICON_SLOT_COUNT] =
    {10, 10, 10, 10, 10, 10, 6, 14, 6, 14, 10, 3, 10, 17, 10, 10, 10};
static const uint16_t kY[RASTAN_EQUIPMENT_ICON_SLOT_COUNT] =
    {0x0010, 0x0038, 0x0054, 0x009A, 0x00C6, 0x0103, 0x012F, 0x012F, 0x014A, 0x014A, 0x0166, 0x0192, 0x0192, 0x0192, 0x01AA, 0x01C8, 0x01E6};
static const uint16_t kFixed14[14] =
    {0x0087, 0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x0086, 0x0083, 0x0084, 0x0085, 0x008E, 0x0090, 0x008F};
static const uint16_t kDynamic[3][3] = {
    {0x006F,0x006C,0x0072},
    {0x0070,0x006D,0x0073},
    {0x0071,0x006E,0x0074}
};

const RastanEquipmentTextLine *Rastan_EquipmentInitialLines(void) { return kInitial; }
const RastanEquipmentTextLine *Rastan_EquipmentFeedLines(void) { return kFeed; }

RastanEquipmentVideoPlan Rastan_EquipmentVideoPlan(void)
{
    RastanEquipmentVideoPlan p;
    p.shadowScbAddress = 0x019DB0u;
    p.shadowScbWordCount = 4u;
    p.shadowScbWordValue = 0x0202u;
    p.paletteFirstSource = 0x0206A9u;
    p.paletteFirstDest = 0xE19E00u;
    p.paletteFirstBytes = 32u;
    p.paletteSecondSource = 0x0221CBu;
    p.paletteSecondDest = 0xE19E20u;
    p.paletteSecondBytes = 32u;
    p.paletteOverrideAddress = 0xE19E24u;
    p.paletteOverrideValue = 0x0FF0u;
    p.perFrameClearAddress = 0x019310u;
    p.perFrameClearBytes = 128u;
    return p;
}

int Rastan_EquipmentBuildIconFrame(uint16_t selector, RastanEquipmentIconFrame *frame)
{
    unsigned phase, i;
    if (frame == NULL || (selector != 0u && selector != 2u && selector != 4u))
        return 0;
    phase = selector / 2u;
    memset(frame, 0, sizeof(*frame));
    frame->animationSelectorBefore = selector;
    frame->animationSelectorAfter = (uint16_t)((selector + 2u) % 6u);
    for (i = 0; i < RASTAN_EQUIPMENT_ICON_SLOT_COUNT; i++)
    {
        frame->x[i] = kX[i];
        frame->y[i] = kY[i];
    }
    frame->shapeToken[0] = kDynamic[phase][0];
    frame->shapeToken[1] = kDynamic[phase][1];
    frame->shapeToken[2] = kDynamic[phase][2];
    for (i = 0; i < 14u; i++)
        frame->shapeToken[i + 3u] = kFixed14[i];
    return 1;
}

static int hooks_valid(const RastanEquipmentRollHooks *h)
{
    return h && h->clearPage297B && h->drawTextCFBB && h->submitIcons0FAD &&
           h->drawQueueDrain331B && h->fullBlit036D1F && h->restore03ECCD &&
           h->publishPalette && h->clear019310 && h->syncE0C02E8D &&
           h->scrollUp036787 && h->wait1EB0;
}

static int submit_icon(RastanEquipmentRollState *s, const RastanEquipmentRollHooks *h)
{
    RastanEquipmentIconFrame f;
    if (!Rastan_EquipmentBuildIconFrame(s->animationSelector, &f))
        return 0;
    h->submitIcons0FAD(&f, s->dp6E, s->dp70, h->user);
    s->animationSelector = f.animationSelectorAfter;
    s->iconFrameCount++;
    return 1;
}

static int abort_return(RastanEquipmentRollState *s)
{
    s->feedWordOffset = 0u;
    s->aborted = 1;
    return 1;
}

int Rastan_EquipmentRollRun(RastanEquipmentRollState *s, const RastanEquipmentRollHooks *h)
{
    unsigned i, group, frame;
    RastanEquipmentVideoPlan p;
    if (!s || !hooks_valid(h) || (s->animationSelector != 0u && s->animationSelector != 2u && s->animationSelector != 4u))
        return -1;
    s->aborted = 0;
    s->feedWordOffset = 0;
    s->dp6E = 0;
    s->dp70 = 0;
    s->scrollOffset = RASTAN_EQUIPMENT_SCROLL_OFFSET;
    h->clearPage297B(h->user);
    for (i = 0; i < RASTAN_EQUIPMENT_INITIAL_LINE_COUNT; i++)
        h->drawTextCFBB(&kInitial[i], h->user);
    if (!submit_icon(s, h))
        return -1;
    s->rawE0C035 |= RASTAN_EQUIPMENT_C035_BITS;
    h->drawQueueDrain331B(h->user);
    s->drawQueueDrainCount++;
    h->fullBlit036D1F(0u, h->user);
    h->restore03ECCD(h->user);
    s->restoreCount++;
    p = Rastan_EquipmentVideoPlan();
    h->publishPalette(&p, h->user);
    if (h->wait1EB0(RASTAN_EQUIPMENT_INITIAL_WAIT, h->user))
        return abort_return(s);

    for (group = 0; group < RASTAN_EQUIPMENT_SCROLL_GROUP_COUNT; group++)
    {
        for (frame = 0; frame < RASTAN_EQUIPMENT_SCROLL_FRAMES_PER_GROUP; frame++)
        {
            s->scrollOffset = RASTAN_EQUIPMENT_SCROLL_OFFSET;
            if (!submit_icon(s, h))
                return -1;
            s->rawE0C035 |= RASTAN_EQUIPMENT_C035_BITS;
            h->clear019310(h->user);
            s->clear9310Count++;
            h->drawQueueDrain331B(h->user);
            s->drawQueueDrainCount++;
            h->syncE0C02E8D(h->user);
            h->scrollUp036787(1u, h->user);
            s->scrollUpCount++;
            h->restore03ECCD(h->user);
            s->restoreCount++;
            if (h->wait1EB0(RASTAN_EQUIPMENT_FRAME_WAIT, h->user))
                return abort_return(s);
            /* Released $0CBB INC $70 precedes DEX/BPL: every scroll row. */
            s->dp70++;
        }
        s->rawE0C035 &= (uint16_t)~RASTAN_EQUIPMENT_C035_BITS;
        if (group < RASTAN_EQUIPMENT_FEED_LINE_COUNT)
        {
            h->drawTextCFBB(&kFeed[group], h->user);
            s->feedWordOffset = (uint16_t)(s->feedWordOffset + 2u);
        }
    }
    if (h->wait1EB0(RASTAN_EQUIPMENT_FINAL_WAIT, h->user))
        return abort_return(s);
    s->feedWordOffset = 0u;
    return 0;
}

