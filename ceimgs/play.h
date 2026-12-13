/*
 CeimGS - Live gameplay interface

 Persistent play state and interfaces for simulation, rendering and optional enhancements.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_PLAY_H
#define CEIMGS_PLAY_H

#include "session.h"
#include "enhanced/gameplay.h"
#include "enhanced/winged_man.h"
#include "enhanced/ground_warrior.h"
#include "enhanced/mantis.h"
#include "enhanced/kemmler.h"
#include "rastan_session_transition.h"
#include "outro.h"
#include "rastan_input_wait.h"
#include "mechanics/rastan_dcb_view_event_gate.h"
#include "bosses/rastan_graton_scheduler.h"
#include "bosses/rastan_slay_scheduler.h"
#include "bosses/rastan_symplegades_scheduler.h"
#include "bosses/rastan_dragon_scheduler.h"
#include "bosses/rastan_dragon_fire_scheduler.h"
#include "bosses/rastan_dragon_death_scheduler.h"
#include "rastan_continue_prompt.h"
#include "rastan_respawn_bootstrap.h"
#include "rastan_player_camera_tail.h"
#include "rastan_player_pipeline.h"
#include "rastan_player_slot0.h"
#include "rastan_session_supervisor.h"
#include "hazards/rastan_fixed_activation.h"
#include "mechanics/rastan_breakable_block_scheduler.h"
#include "mechanics/rastan_collision_shared.h"
#include "mechanics/rastan_terrain_primitives.h"
#include "rastan_pipeline_presentation.h"
#include "progression/rastan_score.h"

/* Presentation sample for permanent type64 multipart columns. */
typedef struct CeimGSColumnSample
{
    uint16_t dcb, x, y, shape, timer, extension, previousExtension;
    uint16_t first[RAST_DRAW_QUEUE_COUNT], end[RAST_DRAW_QUEUE_COUNT];
} CeimGSColumnSample;

/* A pose or independently moving part in one native draw queue.
 * A boss can own several private projectiles in addition to its body.
 * Capacity covers all 60 DCBs and up to four ranges per DCB. */
enum
{
    CEIMGS_PRESENTATION_ACTOR_SLOTS = 60*RAST_DRAW_QUEUE_COUNT
};
typedef enum CeimGSPoseKind
{
    CEIMGS_POSE_ACCEPTED = 0, /* Existing Winged Man/green/bat capture. */
    CEIMGS_POSE_BODY,       /* Post-motion body; reject state transitions. */
    CEIMGS_POSE_PREMOVE,    /* Native draw precedes motion. */
    CEIMGS_POSE_ANCHOR,     /* Render anchor differs from DCB position. */
    CEIMGS_POSE_SEGMENT     /* Moving span, fixed base excluded. */
} CeimGSPoseKind;

typedef struct CeimGSActorPresentationSample
{
    uint16_t dcb, type, x, y, previousX, previousY, timer, frame;
    /* Observe entry as well as the final draw anchor for families with
     * terrain snaps or constructor variants that identify a new actor. */
    uint16_t entryX, entryY, entryAction, entryStep, action, entryVariant;
    /* The next native entry may differ from the actual rendered anchor.
     * part distinguishes a boss's body ranges from its private shots. */
    uint16_t nativeEndX, nativeEndY, endVariant, kind, part, limitX, limitY;
    uint16_t queue, first, end;
} CeimGSActorPresentationSample;

/* Link consecutive observations within a continuous scene, using bounds
 * chosen by the actor-specific capture owner. On rejection use current pose. */
bool CeimGS_ActorPresentationLink(CeimGSActorPresentationSample *now,
    const CeimGSActorPresentationSample *old, unsigned maxDx, unsigned maxDy);

/* Presentation-only translation; false means the translated part origin
 * is outside the native draw band. The current sprite token is unchanged. */
bool CeimGS_ActorPresentationAddress(const CeimGSActorPresentationSample *sample,
    unsigned fraction, uint16_t address, int16_t cameraDx, int16_t cameraDy,
    uint16_t *output);

/* Render-side snapshot of completed simulation work. Interpolation rebuilds
 * the scene in its own page and restore stack, using captured draw queues.
 * A phase change or respawn invalidates continuity between samples. */
typedef struct CeimGSScene
{
    RastanDrawQueues queues;
    CeimGSColumnSample columns[60];
    unsigned columnCount;
    CeimGSActorPresentationSample actors[CEIMGS_PRESENTATION_ACTOR_SLOTS];
    unsigned actorCount;
    uint8_t page[65536], stack[65536];
    struct { uint16_t selector, x, y; } rope[128];
    unsigned ropeCount, valid, phase, respawns;
    uint16_t cameraX, cameraY, previousX, previousY, scrollOffset;
    uint16_t playerX, playerY, previousPlayerX, previousPlayerY;
    uint16_t playerFirst[RAST_DRAW_QUEUE_COUNT], playerEnd[RAST_DRAW_QUEUE_COUNT];
} CeimGSScene;

/* T.14a: read-only observation of one actual warrior dispatch. The
 * platform owns the optional sink and file; no extra terrain reads. */
enum
{
    CEIMGS_WARRIOR_TRACE_READS = 64,
    CEIMGS_WARRIOR_TRACE_PROBES = 16
};
typedef struct CeimGSWarriorTerrainTrace
{
    unsigned phase, frame, respawns, result, readCount, readOverflow, probeCount, probeOverflow;
    uint32_t keys;
    uint16_t dcb, selector, cameraX, cameraY, drawLower, drawUpper;
    unsigned drew;
    RastanDcbView before, motion, after, player;
    struct { uint32_t address; uint16_t word; } reads[CEIMGS_WARRIOR_TRACE_READS];
    struct
    {
        RastanTerrainProbeSetup setup;
        int16_t xShift, yShift;
        uint16_t routine, word;
        int carry; /* -1: clearance exposes only A */
        unsigned readFirst, readEnd;
    } probes[CEIMGS_WARRIOR_TRACE_PROBES];
} CeimGSWarriorTerrainTrace;

typedef void (*CeimGSWarriorTerrainTraceFn)(const CeimGSWarriorTerrainTrace *, void *);

/* The production composition root for one running session. Reconstructed
 * controllers keep their typed state here; service/context fields connect
 * their original memory, terrain, collision, RNG, audio and draw boundaries.
 * The Win32 host advances this owner at simulation deadlines, not at FPS. */
typedef struct CeimGSPlay
{
    CeimGSSession *session;
    CeimGSGameplayMode gameplayMode; /* Hot-swappable between updates; demos are Original. */
    uint32_t enhancedSeed; /* Independent tactical selection. */
    CeimGSWingedManActor wingedActors[CEIMGS_WING_ACTOR_SLOTS];
    CeimGSWingedManActor harpieActors[CEIMGS_WING_ACTOR_SLOTS];
    CeimGSGroundWarriorActor greenActors[CEIMGS_WING_ACTOR_SLOTS];
    CeimGSGroundWarriorActor swordActors[CEIMGS_WING_ACTOR_SLOTS];
    CeimGSGroundWarriorActor skeletonActors[CEIMGS_WING_ACTOR_SLOTS];
    CeimGSGroundWarriorActor serpentActors[CEIMGS_WING_ACTOR_SLOTS];
    CeimGSGroundWarriorActor goatActors[CEIMGS_WING_ACTOR_SLOTS];
    CeimGSKemmlerActor kemmlerActors[CEIMGS_WING_ACTOR_SLOTS];
    CeimGSMantisActor mantisActors[CEIMGS_WING_ACTOR_SLOTS];
    unsigned enhancedRulesUsed; /* Sticky for the whole game, including alternate turns. */
    CeimGSScene scene;
    CeimGSColumnSample pendingColumns[60];
    unsigned pendingColumnCount;
    CeimGSActorPresentationSample pendingActors[CEIMGS_PRESENTATION_ACTOR_SLOTS];
    unsigned pendingActorCount;
    uint8_t screen[65536], stack[65536];
    RastanPlayerMoveState player;
    RastanTerrainMemory terrain;
    RastanTerrainMemory playerTerrain;
    CeimGSWarriorTerrainTraceFn warriorTrace;
    void *warriorTraceUser;
    RastanPlayerCameraTailCompleteState camera;
    RastanIntegrityState integrity;
    RastanPlayerMoveServices moveServices;
    RastanPlayerPipelineState pipeline;
    RastanPlayerPipelineServices pipelineServices;
    /* Frame-local projectile geometry captured before object dispatch. */
    RastanFireSwordSnapshotState snapshot;
    RastanDrawQueues queues;
    RastanRestoreStackState restore;
    RastanShapeExecMemory shapeMemory;
    RastanFrameShapesState frameShapes;
    RastanScrollCopyState scroll;
    RastanPlayerSlot0Context slot0;
    /* Slot-zero rendering/controller work publishes the attack geometry
     * used by the shared collision service during subsequent object updates. */
    RastanPlayerOffenseState offense;
    RastanSessionState engine;
    RastanSessionHooks hooks;
    RastanSessionFrameReport report;
    RastanHealthStatusOutput healthOutput;
    RastanScoreState score;
    RastanSessionTransitionState turn;
    RastanDcbIndex scoreSourceDcb; /* retail $3293 during dispatch */
    RastanPipelinePresentation presentation;
    RastanFixedCallbackServices fixed;
    RastanCollisionSharedState collision;
    RastanCollisionServices collisionServices;
    RastanBreakableStageStateServices breakableStage;
    RastanItemHudIo itemHudIo;
    RastanEncounterSchedulerState encounterState;
    RastanEncounterFrame encounterFrame;
    RastanEncounterSchedulerContext encounterContext;
    RastanGratonKnifeSystem gratonKnives;
    RastanSlayOrbSystem slayOrbs;
    RastanSlaySwoopTarget slayTarget;
    RastanSymBoltState symBolts;
    RastanDragonPrivate dragon;
    RastanDragonDeathRuntime dragonDeath;
    RastanDragonSchedulerContext dragonScheduler;
    RastanDcbViewEventServices viewEvents;
    RastanSessionPestWaveBinding pestWave;
    RastanPestWaveScratch pestScratch;
    RastanPestWaveResult pestResult;
    unsigned stallWaves;
    unsigned bossSteps, outdoorSteps;
    unsigned encountersSpawned, fighterSteps, medusaSteps, wallSteps;
    /* T.03f observational counters; never used by gameplay decisions. */
    unsigned randomDropRolls, randomDropSelected[32], randomDropAllocated[32];
    uint16_t lastRandomDropWord, lastRandomDropSource;
    uint16_t lastEncounterClass, lastEncounterSlot, lastEncounterX, lastEncounterY;
    unsigned encounterClassAllocated[13];
    uint32_t keys;
    uint16_t actorDrawSelector;
    uint8_t invulnerable;
    unsigned mutedAudioRequests;
    unsigned pestSteps, rockSteps, blockBreaks, weaponsCollected, projectileSteps;
    unsigned pursuitSteps, fortressSteps, fishSteps, respawns;
    /* Asynchronous released round transition. */
    int roundIntroPending, roundIntroActive, roundIntroAudioDone;
    unsigned roundIntroDelay;
    uint16_t respawnWait; /* Remaining unpaused host READY milliseconds. */
    uint8_t attackReleaseRequired;
    uint8_t singleAttack, attackPressed; /* optional host attack-edge policy */
    RastanInputLatchState inputLatch;
    RastanContinuePromptState continueState;
    RastanRespawnState respawn;
    unsigned playerHits, enemyKills, effectsDrawn;
    unsigned error;
    uint32_t errorAddress;
    uint16_t errorDcb, errorType;
    uint16_t lastFixedCallback, lastFixedRecord;
    uint16_t nextPc;
    unsigned demoActive, demoEnded;
    unsigned gameOverPending;
    CeimGSOutro *outro;
    unsigned outroPlayed;
    unsigned gameCompletePending;
} CeimGSPlay;

CeimGSPlay *CeimGS_PlayEnter(CeimGSSession *session);
int CeimGS_PlayPresent(CeimGSPlay *play, unsigned fraction, uint8_t output[65536]);
int CeimGS_PlayPresentWater(CeimGSPlay *play, unsigned fraction, int waterAnimation,
    uint8_t output[65536]);
int CeimGS_PlaySkipSublevel(CeimGSPlay *play);
/* Production host presentation policy; original $00B4 remains in apple_iigs. */
enum
{
    CEIMGS_RESPAWN_READY_MS = 1500u,
    CEIMGS_NOMINAL_FRAME_MS = 33u
};
int CeimGS_PlayFrame(CeimGSPlay *play, uint32_t keys);
int CeimGS_PlayFrameElapsed(CeimGSPlay *play, uint32_t keys, unsigned elapsedMs);
/* After exhausted-player GAME OVER/name entry: -1 error, 0 frontend, 1 READY. */
int CeimGS_PlayNextTurn(CeimGSPlay *play);
void CeimGS_PlayDestroy(CeimGSPlay *play);
#endif

