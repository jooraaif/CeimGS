/*
 CeimGS - Sampled sound effects interface

 Declarations and interfaces for the reconstructed routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SFX_SERVICE_H
#define RASTAN_SFX_SERVICE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

enum
{
    RASTAN_SFX_SLOT_COUNT = 6,
    RASTAN_SFX_MAX_DOC_WRITES = 21,
    RASTAN_SFX_COPY_COUNT = 2
};

#define RASTAN_SFX_RETAIL_ADDRESS UINT32_C(0x030087)
#define RASTAN_SFX_VOLUME_OVERRIDE_TOKEN UINT16_C(0x9B95)
#define RASTAN_SFX_VOLUME_OVERRIDE_WORD UINT16_C(0x4040)

typedef struct RastanSfxState
{
    uint16_t slotWord0[RASTAN_SFX_SLOT_COUNT]; /* $03:0DC3 */
    uint16_t slotWord1[RASTAN_SFX_SLOT_COUNT]; /* $03:0DCF */
    uint16_t priority[RASTAN_SFX_SLOT_COUNT];  /* $03:0DDB */
} RastanSfxState;

    typedef struct RastanSfxGates
    {
        uint16_t raw2A23; /* SOUND EFFECTS enable word; zero disables */
        uint16_t raw2A1F; /* Pass136 extended-audio capability word */
        uint16_t raw9D2B; /* raw retail volume-override discriminator */
    } RastanSfxGates;

    typedef struct RastanSfxCopySpan
    {
        uint8_t sourceBank;
        uint16_t sourceAddress;
        uint16_t docDestination;
        uint16_t length;
    } RastanSfxCopySpan;

    typedef struct RastanDocWrite
    {
        uint8_t reg;
        uint8_t value;
    } RastanDocWrite;

    typedef struct RastanSfxPlan
    {
        uint16_t rawA;
        uint16_t rawX;
        uint16_t rawY;
        uint16_t effectiveX;
        uint8_t slot;
        uint16_t maskedPriority;
        uint16_t oscillatorBase;
        uint16_t docBase;
        bool preempted;
        size_t copyCount;
        RastanSfxCopySpan copies[RASTAN_SFX_COPY_COUNT];
        size_t docWriteCount;
        RastanDocWrite docWrites[RASTAN_SFX_MAX_DOC_WRITES];
    } RastanSfxPlan;

    typedef enum RastanSfxResult
    {
        RAST_SFX_DISABLED = 0,
        RAST_SFX_CATEGORY_REJECTED,
        RAST_SFX_SLOT_REJECTED,
        RAST_SFX_PRIORITY_REJECTED,
        RAST_SFX_ACCEPTED
    } RastanSfxResult;

    typedef void (*RastanSfxSinkFn)(
    uint16_t dcb,
    RastanSfxResult result,
    const RastanSfxPlan *plan,
    void *user);

    typedef struct RastanSfxRawAdapter
    {
        RastanSfxState *state;
        RastanSfxGates gates;
        RastanSfxSinkFn sink;
        void *sinkUser;
    } RastanSfxRawAdapter;

    void Rastan_SfxInitShippingState(RastanSfxState *state);

    RastanSfxResult Rastan_SfxSubmit(
    RastanSfxRawAdapter *adapter,
    uint16_t dcb,
    uint16_t a,
    uint16_t x,
    uint16_t y,
    RastanSfxPlan *planOut);

    void Rastan_SfxRawDcbCallback(
    uint16_t dcb,
    uint16_t a,
    uint16_t x,
    uint16_t y,
    void *user);

#ifdef __cplusplus
}
#endif

#endif
