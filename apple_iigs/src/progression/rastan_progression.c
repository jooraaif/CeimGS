/*
 CeimGS - Game progression

 Reconstruct native stage and round progression decisions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_progression.h"

/*
 * Shipping 12-phase model.
 *
 * $02:0AFF contains:
 *   1,1,1, 2,2,2, 3,3,3, 4,4,4
 *
 * The two role-repeating raw long-pointer tables live at $02:299F and
 * $02:29CF. Their exact low-level consumers remain intentionally neutral.
 */
const RastanPhaseDef g_rastanPhases[12] = {
    {  0, 1, RAST_PHASE_SECTION_FIRST,  0x030F1B, 0x0311E1 },
    {  1, 1, RAST_PHASE_SECTION_SECOND, 0x031D88, 0x031D88 },
    {  2, 1, RAST_PHASE_BOSS,           0x032E85, 0x033004 },
    {  3, 2, RAST_PHASE_SECTION_FIRST,  0x030F1B, 0x0311E1 },
    {  4, 2, RAST_PHASE_SECTION_SECOND, 0x031D88, 0x031D88 },
    {  5, 2, RAST_PHASE_BOSS,           0x032E85, 0x033004 },
    {  6, 3, RAST_PHASE_SECTION_FIRST,  0x030F1B, 0x0311E1 },
    {  7, 3, RAST_PHASE_SECTION_SECOND, 0x031D88, 0x031D88 },
    {  8, 3, RAST_PHASE_BOSS,           0x032E85, 0x033004 },
    {  9, 4, RAST_PHASE_SECTION_FIRST,  0x030F1B, 0x0311E1 },
    { 10, 4, RAST_PHASE_SECTION_SECOND, 0x031D88, 0x031D88 },
    { 11, 4, RAST_PHASE_BOSS,           0x032E85, 0x033004 }
};

/* Shipping $02:2153: high-bit text pairs 1A,1B,1C ... 4C. */
static const char *const g_rastanPhaseTags[12] = {
    "1A", "1B", "1C", "2A", "2B", "2C",
    "3A", "3B", "3C", "4A", "4B", "4C"
};

/*
 * Shipping final-game section exits.
 * visualType is the DCB used to draw the round-specific exit barrier/setpiece.
 * It is NOT, by itself, the event dispatcher.
 */
const RastanSectionExitDef g_rastanSectionExits[8] = {
    { 0,  0x36, 0x0FE8 }, /* RND1A */
    { 1,  0x6E, 0x0320 }, /* RND1C */
    { 3,  0x4A, 0x0FE8 }, /* RND2A */
    { 4,  0x70, 0x0320 }, /* RND2C */
    { 6,  0x66, 0x0FE8 }, /* RND3A */
    { 7,  0x72, 0x0220 }, /* RND3C */
    { 9,  0x74, 0x0FA8 }, /* RND4A */
    { 10, 0x80, 0x0500 }  /* RND4B */
};

/*
 * Transition text is driven by three parallel shipping tables:
 *   X positions   @ $02:2483
 *   Y positions   @ $02:24BD
 *   text pointers @ $02:24F7
 *
 * $02:2469 supplies the list byte offset. Only phases 3,6,9 and terminal 12
 * have lists: $0000, $000E, $001A and $0028 respectively.
 */
static const RastanNarrativeLine g_round2Intro[] = {
    { 80,  48, "YOU HAVE COME FAR," },
    { 72,  64, "BRAVE WARRIOR. BUT," },
    { 72,  80, "YOUR JOURNEY HAS JUST" },
    { 72,  96, "BEGUN." },
    {100, 128, "ONWARD!" },
    { 80, 144, "TO YOUR DESTINY!" }
};

static const RastanNarrativeLine g_round3Intro[] = {
    { 80,  56, "YOU ARE A BRAVE" },
    { 72,  72, "FIGHTER INDEED TO HAVE" },
    { 72,  88, "REACHED THIS POINT," },
    { 72, 104, "BUT THE QUEST GOES" },
    { 72, 120, "EVER ON." }
};

static const RastanNarrativeLine g_round4Intro[] = {
    { 80,  40, "YOU HAVE DONE WELL" },
    { 72,  56, "MY FRIEND. THE LAST" },
    { 72,  72, "LEG OF YOUR JOURNEY" },
    { 72,  88, "IS AT HAND." },
    { 80, 120, "AND THEN... THE VILE" },
    { 72, 136, "CREATURE YOU SEEK!" }
};

static const RastanNarrativeLine g_gameComplete[] = {
    {100,   8, "WELL DONE," },
    { 80,  24, "VALIANT ADVENTURER!" },
    { 80,  56, "ALL OF LOGRATH IS IN" },
    { 72,  72, "YOUR DEBT. YOUR DEEDS" },
    { 72,  88, "WILL BE REMEMBERED AND" },
    { 72, 104, "HONORED BY OUR PEOPLE." },
    { 84, 136, "YOUR NAME WILL BE" },
    {104, 152, "LEGEND!--*" }
};

/*
 * $02:2435 is a 13-entry transition-pointer table, including terminal phase
 * 12. Only the four narrative transitions are non-$FFFFFFFF. Pass92 proves
 * these four $E0:xxxx values are packed ENDPIC1..4 LZW source pointers for
 * the resident-memory $00:2B29 decoder.
 */
const RastanTransitionDef g_rastanTransitions[4] = {
    {  3, { 0x00E05900 }, g_round2Intro,  (uint16_t)(sizeof(g_round2Intro)  / sizeof(g_round2Intro[0])) },
    {  6, { 0x00E06200 }, g_round3Intro,  (uint16_t)(sizeof(g_round3Intro)  / sizeof(g_round3Intro[0])) },
    {  9, { 0x00E06B00 }, g_round4Intro,  (uint16_t)(sizeof(g_round4Intro)  / sizeof(g_round4Intro[0])) },
    { 12, { 0x00E07400 }, g_gameComplete, (uint16_t)(sizeof(g_gameComplete) / sizeof(g_gameComplete[0])) }
};

uint16_t Rastan_GetRoundForPhase(uint16_t phase)
{
    return phase < 12 ? g_rastanPhases[phase].round : 0;
}

RastanPhaseRole Rastan_GetPhaseRole(uint16_t phase)
{
    return phase < 12 ? g_rastanPhases[phase].role : RAST_PHASE_INVALID;
}

const char *Rastan_GetPhaseTag(uint16_t phase)
{
    return phase < 12 ? g_rastanPhaseTags[phase] : 0;
}

const RastanTransitionDef *Rastan_GetTransitionForPhase(uint16_t phase)
{
    unsigned i;
    for (i = 0; i < 4; ++i)
    {
        if (g_rastanTransitions[i].phase == phase)
            return &g_rastanTransitions[i];
    }
    return 0;
}

uint16_t Rastan_GetEventCallbackAddress(uint16_t selectorOffset)
{
    /* Shipping table $02:00DF: word $9B7B, word $9B23. */
    static const uint16_t callback[2] = { 0x9B7B, 0x9B23 };
    return callback[(selectorOffset == RAST_EVENT_CALLBACK_ALT_OFFSET) ? 1 : 0];
}

void Rastan_AdvanceExitPhase(uint16_t *phaseIndex, int16_t *phaseAuxState)
{
    /* Exit handlers: INC $2A2F ; INC $2A2D. */
    ++*phaseAuxState;
    ++*phaseIndex;
}

void Rastan_AdvanceTimedPhase(uint16_t *phaseIndex, int16_t *phaseAuxState)
{
    /* Type $56 @ $02:452D: INC $2A2D ; DEC $2A2F on timer expiry. */
    ++*phaseIndex;
    --*phaseAuxState;
}
