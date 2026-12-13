/*
 CeimGS - Session polling gates

 Shared state and definitions for native polling decisions.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_POLL_GATE_STATE_H
#define RASTAN_POLL_GATE_STATE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Pass 143: final-retail direct-access ownership for resident word $02:2A35.
 *
 * The shipping binaries prove a zero initialization and one poll-loop read.
 * No stronger purpose-name is claimed because no direct commercial nonzero
 * producer exists in the whole-image census.
 */
enum
{
    RASTAN_POLL_GATE_ADDRESS = 0x2A35,
    RASTAN_POLL_GATE_RESET_PC = 0x00E3,
    RASTAN_POLL_GATE_READ_PC = 0x019B,
    RASTAN_POLL_GATE_RESET_VALUE = 0x0000
};

typedef enum RastanPollGateAction
{
    RASTAN_POLL_GATE_CONTINUE_FRAME = 0,
    RASTAN_POLL_GATE_HOLD_NO_KEY,
    RASTAN_POLL_GATE_HANDLE_KEY
} RastanPollGateAction;

/*
 * Model the exact $0195..$01A0 branch relation.
 * A pending keyboard byte wins before $2A35 is read.  With no key pending,
 * zero proceeds to the frame path and nonzero repeats the keyboard poll.
 */
RastanPollGateAction Rastan_PollGateClassify(
    uint16_t pollGateWord,
    bool keyboardPending);

#ifdef __cplusplus
}
#endif

#endif
