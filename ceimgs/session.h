/*
 CeimGS - Game session interface

 Logical memory banks, session state and host service callbacks.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_SESSION_H
#define CEIMGS_SESSION_H

#include "resources.h"
#include "rastan_audio_services.h"
#include "rastan_new_game_reset.h"
#include "rastan_rng.h"
#include "rastan_health_status.h"

/* Logical Apple IIgs memory and session-level state. The bank arrays
 * retain native address semantics without mapping those addresses into
 * Windows process memory; resident banks are supplied by resources. */
typedef struct CeimGSSession
{
    CeimGSResources *resources; /* borrowed from the application */
    uint8_t bank00[65536];
    uint8_t bank01[65536];
    uint8_t bankE1[65536];
    RastanNewGameState newGame;
    RastanRngState rng;
    RastanHealthStatusState health;
    RastanRngReadTimeHex clock;
    /* Optional platform audio consumer; requests originate in retail movement. */
    void (*waveSound)(uint16_t a, uint16_t x, uint16_t y, void *user);
    void *waveSoundUser;
    void (*sampledSound)(uint16_t a, uint16_t x, uint16_t y, void *user);
    const RastanAudioServices *audioServices;
    uint64_t audioSamplesRendered;
    uint16_t audioSequenceCursor;
    unsigned audioSequenceEnded;
    uint32_t audioSequenceOverride; /* $230B narrative or END stream, zero during play */
    unsigned waveSoundRequests;
    /* Host listening policy: silence only heartbeat during death/READY. */
    unsigned heartbeatSuppressed;
    unsigned memoryErrors;
    int hudReady;
} CeimGSSession;

/* Original $00E3 reset including $D179 RNG and $099D HUD. No frame is faked.
 * E1 is prepared here, but only a completed phase/frame may become visible. */
CeimGSSession *CeimGS_CreateSession(CeimGSResources *resources,
    const RastanRngReadTimeHex *clock, uint16_t playerMode,
    uint16_t highScoreLo, uint16_t highScoreHi);
uint8_t CeimGS_SessionRead8(uint32_t address, void *session);
void CeimGS_SessionWrite8(uint32_t address, uint8_t value, void *session);
int CeimGS_SessionRedrawHud(CeimGSSession *session, uint16_t health, uint16_t reserves);
int CeimGS_SessionRedrawLives(CeimGSSession *session, uint16_t reserves);
void CeimGS_DestroySession(CeimGSSession *session);

#endif
