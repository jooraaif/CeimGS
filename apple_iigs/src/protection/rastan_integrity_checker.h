/*
 CeimGS - Original integrity checks interface

 Types and declarations for original integrity checks.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_INTEGRITY_CHECKER_H
#define RASTAN_INTEGRITY_CHECKER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RASTAN_POST_CAMERA_TAIL_ADDR             0x03CA37u
#define RASTAN_INTEGRITY_ENTRY_ADDR              0x03CA52u
#define RASTAN_INTEGRITY_STATE_REGISTER_ADDR     0xE0C068u
#define RASTAN_INTEGRITY_STATE_REGISTER_CLEAR    0x0030u
#define RASTAN_INTEGRITY_OLD_PLAYER_X_ADDR       0x029D35u
#define RASTAN_INTEGRITY_OLD_PLAYER_Y_ADDR       0x029D37u

#define RASTAN_INTEGRITY_SELECTOR_X_ADDR         0x03CCC9u
#define RASTAN_INTEGRITY_SELECTOR_STATE_ADDR     0x03CCCDu
#define RASTAN_INTEGRITY_ROLLING_ADDR            0x03CCCFu
#define RASTAN_INTEGRITY_SELECTOR_X              0x008Eu
#define RASTAN_INTEGRITY_RNG_SCRATCH_DP_ADDR     0x0000AAu
#define RASTAN_INTEGRITY_RNG_HELPER_ADDR         0x02D107u
#define RASTAN_INTEGRITY_CHUNK_BYTES             0x0040u

#define RASTAN_INTEGRITY_BANK_SCATTER_ADDR       0x03E12Bu
#define RASTAN_INTEGRITY_START_LO_SCATTER_ADDR   0x03E2C2u
#define RASTAN_INTEGRITY_START_HI_SCATTER_ADDR   0x03E427u
#define RASTAN_INTEGRITY_END_LO_SCATTER_ADDR     0x03E58Cu
#define RASTAN_INTEGRITY_END_HI_SCATTER_ADDR     0x03E6F1u

#define RASTAN_INTEGRITY_FAILURE_SERVICE_ADDR    0x02275Du
#define RASTAN_INTEGRITY_FAILURE_PUSH_WORD1      0x1A00u
#define RASTAN_INTEGRITY_FAILURE_PUSH_WORD2      0x060Fu
#define RASTAN_INTEGRITY_FAILURE_PEA_WORD        0x0000u
#define RASTAN_INTEGRITY_FAILURE_C068_VALUE      0x0000u
#define RASTAN_INTEGRITY_FAILURE_RTL_STORED_PC   0x060Fu
#define RASTAN_INTEGRITY_FAILURE_RTL_BANK        0x00u
#define RASTAN_INTEGRITY_FAILURE_RTL_TARGET      UINT32_C(0x00000610)

#define RASTAN_INTEGRITY_REGION_COUNT            31u
#define RASTAN_INTEGRITY_INVALID_SELECTOR        31u

typedef struct RastanIntegrityRegion
{
    uint8_t selector;
    uint8_t bank;
    uint16_t startAddress;
    uint16_t endAddress;      /* expected hash word lives here */
    uint16_t expectedHash;    /* shipping image value at endAddress */
} RastanIntegrityRegion;

typedef enum RastanIntegrityStepResult
{
    RASTAN_INTEGRITY_IN_PROGRESS = 0,
    RASTAN_INTEGRITY_REGION_PASS,
    RASTAN_INTEGRITY_REGION_FAIL,
    RASTAN_INTEGRITY_INVALID_STATE
} RastanIntegrityStepResult;

typedef struct RastanIntegrityState
{
    /* Mirrors $03:CCCD: sign bit means choose a new region on this update. */
    uint16_t selectorState;
    uint16_t rolling;

    /* Shipping selection perturbs the RNG result scratch at DP $AA. */
    uint16_t rngScratch;

    uint8_t bank;
    uint16_t currentAddress;
    uint16_t endAddress;
} RastanIntegrityState;


typedef struct RastanIntegrityFailureBridgePlan
{
    uint16_t pushedWord1;       /* $1A00; low byte becomes RTL bank byte */
    uint16_t pushedStoredPc;    /* $060F; RTL increments to $0610 */
    uint16_t consumedByPla;     /* $0000; written to C068 on mismatch */
    uint8_t rtlBank;
    uint32_t rtlTargetLongAddress;
    uint32_t failureServiceLongAddress;
    uint16_t c068FailureValue;
} RastanIntegrityFailureBridgePlan;

/*
 * Exact destructive mismatch continuation from $03:CAD2..$03:CAF3.
 * This models only the stack/control result; it does not emulate the unsafe
 * hardware/audio side effects of $02:275D.
 */
RastanIntegrityFailureBridgePlan
Rastan_IntegrityFailureBridgePlan(void);

typedef bool (*RastanIntegrityReadWord)(void *user,
                                             uint8_t bank,
                                             uint16_t address,
                                             uint16_t *outWord);

extern const RastanIntegrityRegion
    g_rastanIntegrityRegions[RASTAN_INTEGRITY_REGION_COUNT];

const RastanIntegrityRegion *Rastan_IntegrityRegionForSelector(uint8_t selector);

/* Exact rolling recurrence used by $03:CAB1..$03:CAB9. */
uint16_t Rastan_IntegrityHashWord(uint16_t rolling, uint16_t word);
uint16_t Rastan_IntegrityHashBuffer(uint16_t rolling,
                                         const uint8_t *bytes,
                                         size_t byteCount);

/*
 * Exact selector loop from $03:CA60..$03:CA92, normalized into state fields.
 * It decrements rngScratch before masking, rejects the previous selector,
 * rejects selector 31, selects the next region and zeroes the rolling hash.
 */
bool Rastan_IntegrityBeginRegion(RastanIntegrityState *state);

/*
 * Process at most one shipping $40-byte chunk.  On region completion the
 * sign bit is restored in selectorState exactly as the retail code does.
 */
RastanIntegrityStepResult Rastan_IntegrityStep(
    RastanIntegrityState *state,
    RastanIntegrityReadWord readWord,
    void *user);

#endif
