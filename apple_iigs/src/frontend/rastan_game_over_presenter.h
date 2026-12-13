/*
 CeimGS - Game-over presentation interface

 Types and declarations for game-over presentation.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_GAME_OVER_PRESENTER_H
#define RASTAN_GAME_OVER_PRESENTER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RASTAN_GAME_OVER_LONG_WAIT = 0x012C,
    RASTAN_GAME_OVER_SFX_WAIT = 0x003C,
    RASTAN_GAME_OVER_SFX_A = 0x1100,
    RASTAN_GAME_OVER_SFX_X = 0xFFFF,
    RASTAN_GAME_OVER_SFX_Y = 0xFF00
};

typedef struct RastanGameOverText
{
    uint16_t sourceAddress;
    uint16_t x;
    uint16_t y;
    char text[9];
} RastanGameOverText;

typedef struct RastanGameOverPlan
{
    uint16_t playerIndex;
    RastanGameOverText player;
    RastanGameOverText game;
    RastanGameOverText over;
    uint32_t bonfireSource;
    uint32_t bonfireDestination;
    uint16_t bonfireSourceBank;
    uint16_t bonfireDestinationBank;
    uint32_t lowerPageSelfCopyStart;
    uint16_t lowerPageSelfCopyBytes;
    uint32_t paletteCopySource;
    uint32_t paletteCopyDestination;
    uint16_t paletteCopyBytes;
    uint16_t waitCount;
    int audioQuiesceBeforeWait;
} RastanGameOverPlan;

typedef void (*RastanGameOverVoidFn)(void *user);
typedef void (*RastanGameOverTextFn)(const RastanGameOverText *text, void *user);
typedef void (*RastanGameOverSfxFn)(uint16_t a, uint16_t x, uint16_t y, void *user);
typedef int (*RastanGameOverWaitFn)(uint16_t count, void *user);
typedef void (*RastanGameOverPlanFn)(const RastanGameOverPlan *plan, void *user);


/*
 * Pass205 typed production binding.  Historical RastanGameOverHooks remain
 * source-ABI/history only; production callers should use this binding so the
 * released $073C owner selects the already reconstructed services itself.
 */
struct RastanSfxRawAdapter;
struct RastanAudioTransitionState;
struct RastanInputLatchState;
struct RastanInputWaitHooks;
struct RastanInputWaitResult;

typedef uint8_t (*RastanGameOverRead8Fn)(uint32_t address24, void *user);
typedef void (*RastanGameOverWrite8Fn)(uint32_t address24, uint8_t value, void *user);
typedef int (*RastanGameOverAudioProgressFn)(void *user);

typedef struct RastanGameOverTypedBinding
{
    RastanGameOverRead8Fn read8;
    RastanGameOverWrite8Fn write8;
    void *memoryUser;

    const uint8_t *bonfirePacked;
    size_t bonfirePackedSize;
    uint8_t *decodeScratch;
    size_t decodeScratchSize;

    struct RastanSfxRawAdapter *sfxAdapter;
    uint16_t sfxDcb;
    struct RastanAudioTransitionState *audioTransition;

    struct RastanInputLatchState *inputState;
    const struct RastanInputWaitHooks *inputWaitHooks;
    struct RastanInputWaitResult *inputWaitResult;
    uint32_t maxC018Reads;

    RastanGameOverAudioProgressFn progressAudio;
    void *audioProgressUser;
    uint32_t maxAudioProgressSteps;

    uint16_t glyphAndMask;
} RastanGameOverTypedBinding;

typedef struct RastanGameOverHooks
{
    RastanGameOverVoidFn pageClear297B;
    RastanGameOverPlanFn setupHardwareScbs;
    RastanGameOverPlanFn presentBonfire2B29;
    RastanGameOverPlanFn selfCopyLowerPage;
    RastanGameOverTextFn drawTextCFBB;
    RastanGameOverSfxFn sampledSfx030087;
    RastanGameOverPlanFn copyPalette;
    RastanGameOverVoidFn audioQuiesce02270C;
    RastanGameOverWaitFn wait1EB0;
    RastanGameOverPlanFn cleanupShadowScbs;
    void *user;
} RastanGameOverHooks;


/* Typed Pass205 owner: no historical game-over hook is host-selectable. */
int Rastan_GameOverRunTyped(uint16_t playerIndex,
                                 uint16_t sfxEnableWord,
                                 uint16_t *rawE0C035,
                                 uint16_t *rawE0C068,
                                 const RastanGameOverTypedBinding *binding);

/* playerIndex is shipping $2A3D and must be 0 or 1; sfxEnableWord is Pass-134 SOUND EFFECTS $2A23. */
int Rastan_GameOverBuildPlan(uint16_t playerIndex,
                                  uint16_t sfxEnableWord,
                                  RastanGameOverPlan *plan);

/* Execute resident $02:073C at backend boundaries. Timed-wait Carry is intentionally ignored by shipping. */
int Rastan_GameOverRun(uint16_t playerIndex,
                            uint16_t sfxEnableWord,
                            uint16_t *rawE0C035,
                            uint16_t *rawE0C068,
                            const RastanGameOverHooks *hooks);

#ifdef __cplusplus
}
#endif

#endif
