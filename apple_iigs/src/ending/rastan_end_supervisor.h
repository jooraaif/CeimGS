/*
 CeimGS - Ending sequence control interface

 Types and declarations for ending sequence control.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_END_SUPERVISOR_H
#define RASTAN_END_SUPERVISOR_H
#include <stdint.h>
#include "rastan_audio_enable_state.h"
#ifdef __cplusplus
extern "C" {
#endif

enum { RASTAN_END_THRESHOLD_COUNT = 4, RASTAN_END_TAIL_CLEAR_BYTES = 0x300 };
typedef struct RastanEndSupervisorPlan
{
    uint16_t saved_sound_effects_enable;
    uint16_t saved_music_enable;
    uint16_t forced_audio_enable_value;
    uint16_t audio_init_a;
    uint16_t audio_init_x;
    uint16_t audio_tail_sentinel;
    uint16_t scroll_offset_zero;
    uint16_t thresholds[RASTAN_END_THRESHOLD_COUNT];
    uint16_t post_wait_delay;
    uint16_t tail_clear_start;
    uint16_t tail_clear_bytes;
} RastanEndSupervisorPlan;
int Rastan_BuildEndSupervisorPlan(uint16_t soundEffectsEnable, uint16_t musicEnable,
                                       RastanEndSupervisorPlan *out);
/* Compatibility spellings from the pre-Pass-134 Pass-98 API. */
#define saved_audio_gate saved_sound_effects_enable
#define saved_audio_word saved_music_enable
#define forced_audio_value forced_audio_enable_value
#ifdef __cplusplus
}
#endif
#endif
