/*
 CeimGS - Scanline audio sequencing interface

 Declarations and interfaces for the reconstructed routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_SCANLINE_AUDIO_H
#define RASTAN_SCANLINE_AUDIO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

typedef uint8_t (*RastanScanRead8Fn)(uint32_t address24, void *user);
    typedef void (*RastanScanWrite8Fn)(uint32_t address24, uint8_t value, void *user);

    typedef struct RastanScanlineState
    {
        int16_t cadenceBE;
        uint16_t ptr72;
        int16_t state74;
        uint16_t countdown76;
    } RastanScanlineState;

    typedef void (*RastanLatch0D93Fn)(void *user);
    typedef uint16_t (*RastanCommand0C6CFn)(RastanScanlineState *state, void *user);

    typedef struct RastanScanlineHooks
    {
        RastanScanRead8Fn read8;
        RastanScanWrite8Fn write8;
        RastanLatch0D93Fn latch0D93;
        RastanCommand0C6CFn command0C6C;
        void *user;
    } RastanScanlineHooks;

    typedef enum RastanScanlineResult
    {
        RAST_SCANLINE_SKIP_CADENCE = 0,
        RAST_SCANLINE_INACTIVE,
        RAST_SCANLINE_COUNTDOWN,
        RAST_SCANLINE_STREAM_DURATION,
        RAST_SCANLINE_STREAM_RESTART,
        RAST_SCANLINE_STREAM_STOP
    } RastanScanlineResult;

    typedef struct RastanScanlineStepResult
    {
        RastanScanlineResult result;
        uint16_t clearWord;
        unsigned commandCalls;
    } RastanScanlineStepResult;

/* Exact private helper at final RASTAN2 $03:0C37..$0C6B. */
    int Rastan_AudioRamp0C37(const RastanScanlineHooks *hooks);

/*
 * Exact scheduler at $03:0AB0..$0B2F, except $0C6C remains an explicit
 * command-interpreter callback.  $0D93 is bound through the supplied callback.
 */
    int Rastan_ScanlineAudioStep0AB0(RastanScanlineState *state,
                                      const RastanScanlineHooks *hooks,
                                      RastanScanlineStepResult *result);

#ifdef __cplusplus
}
#endif
#endif
