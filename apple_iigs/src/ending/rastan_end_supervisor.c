/*
 CeimGS - Ending sequence control

 Coordinate native ending sequence phases and presentation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_end_supervisor.h"
#include <string.h>
int Rastan_BuildEndSupervisorPlan(uint16_t soundEffectsEnable, uint16_t musicEnable,
                                       RastanEndSupervisorPlan *out)
{
    static const uint16_t t[4] = {0x1043, 0x10A9, 0x18E1, 0x196D};
    if (!out)
        return 0;
    memset(out, 0, sizeof(*out));
    out->saved_sound_effects_enable = soundEffectsEnable;
    out->saved_music_enable = musicEnable;
    out->forced_audio_enable_value = RAST_AUDIO_ENABLED_WORD;
    out->audio_init_a = 0x0F6F;
    out->audio_init_x = 0x000F;
    out->audio_tail_sentinel = 0xFFFF;
    out->scroll_offset_zero = 0;
    memcpy(out->thresholds, t, sizeof(t));
    out->post_wait_delay = 0x0078;
    out->tail_clear_start = 0x9D00;
    out->tail_clear_bytes = RASTAN_END_TAIL_CLEAR_BYTES;
    return 1;
}
