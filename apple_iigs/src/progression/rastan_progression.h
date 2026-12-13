/*
 CeimGS - Game progression interface

 Types and declarations for game progression.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PROGRESSION_H
#define RASTAN_PROGRESSION_H

#include <stdint.h>
#include "../dcb/rastan_dcb_runtime.h"

typedef enum RastanPhaseRole
{
    RAST_PHASE_SECTION_FIRST = 0,
    RAST_PHASE_SECTION_SECOND = 1,
    RAST_PHASE_BOSS = 2,
    RAST_PHASE_INVALID = 3
} RastanPhaseRole;

typedef struct RastanPhaseDef
{
    uint16_t phase;
    uint16_t round;
    RastanPhaseRole role;
    uint32_t primaryDataPtr;
    uint32_t secondaryDataPtr;
} RastanPhaseDef;

typedef struct RastanSectionExitDef
{
    uint16_t phase;
    RastanDcbType visualType;
    uint16_t playerXThreshold;
} RastanSectionExitDef;

typedef struct RastanNarrativeLine
{
    uint16_t x;
    uint16_t y;
    const char *text;
} RastanNarrativeLine;

typedef struct RastanTransitionDef
{
    uint16_t phase;              /* 3, 6, 9, or terminal 12 */
    union {
        uint32_t packedTransitionImagePtr; /* Pass92: ENDPIC LZW source */
        uint32_t rawTransitionPtr;         /* compatibility spelling */
    };
    const RastanNarrativeLine *lines;
    uint16_t lineCount;
} RastanTransitionDef;

extern const RastanPhaseDef g_rastanPhases[12];
extern const RastanSectionExitDef g_rastanSectionExits[8];
extern const RastanTransitionDef g_rastanTransitions[4];

/* Two-entry resident event callback table at shipping $02:00DF. */
enum
{
    RAST_EVENT_CALLBACK_NORMAL_OFFSET = 0,
    RAST_EVENT_CALLBACK_ALT_OFFSET = 2
};

uint16_t Rastan_GetRoundForPhase(uint16_t phase);
RastanPhaseRole Rastan_GetPhaseRole(uint16_t phase);
const char *Rastan_GetPhaseTag(uint16_t phase);
const RastanTransitionDef *Rastan_GetTransitionForPhase(uint16_t phase);
uint16_t Rastan_GetEventCallbackAddress(uint16_t selectorOffset);

/* Shipping post-boss 60-tick phase-transition controller at $02:4520/$452D. */
enum
{
    RAST_DCB_POST_BOSS_PHASE_DELAY = 0x56,
    RAST_DCB_TIMED_PHASE_ADVANCE = RAST_DCB_POST_BOSS_PHASE_DELAY
};

/*
 * Semantic transition helpers. The shipping game performs the callback
 * change by patching the operand of the JMP at $02:9D2A.
 */
void Rastan_AdvanceExitPhase(uint16_t *phaseIndex, int16_t *phaseAuxState);
void Rastan_AdvanceTimedPhase(uint16_t *phaseIndex, int16_t *phaseAuxState);

#endif
