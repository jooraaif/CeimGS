/*
 CeimGS - Audio enable state interface

 Declarations and interfaces for the reconstructed routines.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_AUDIO_ENABLE_STATE_H
#define RASTAN_AUDIO_ENABLE_STATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/*
 * Pass134 commercial shared audio-enable ABI.
 *
 * Pass209 restored a conservative constant-only header when the active Pass134
 * source/API appeared absent. Pass214 restored an implementation-grade portable
 * contract from commercial evidence. Pass215 subsequently found the original
 * Pass134 source/header/test under older duplicate Drive IDs and recovered the
 * exact historical helper spellings into this canonical superset.
 */
    enum
    {
        RAST_AUDIO_DISABLED_WORD = 0x0000,
        RAST_AUDIO_ENABLED_WORD = 0xFFFF,
        RAST_MUSIC_ENABLE_ADDRESS = 0x2A21,
        RAST_SOUND_EFFECTS_ENABLE_ADDRESS = 0x2A23,

    /* Exact historical Pass134 spellings, recovered during Pass215. */
        RAST_MUSIC_ENABLE_ADDR = RAST_MUSIC_ENABLE_ADDRESS,
        RAST_SFX_ENABLE_ADDR = RAST_SOUND_EFFECTS_ENABLE_ADDRESS,
        RAST_AUDIO_RESIDENT_BANK = 0x02,
        RAST_AUDIO_ENGINE_BANK = 0x03,
        RAST_AUDIO_END_BANK = 0x0F
    };

    typedef enum RastanAudioEnableImage
    {
        RAST_AUDIO_ENABLE_IMAGE_RASTAN1 = 1,
        RAST_AUDIO_ENABLE_IMAGE_RASTAN2 = 2,
        RAST_AUDIO_ENABLE_IMAGE_END = 3
    } RastanAudioEnableImage;

    typedef struct RastanAudioEnableAccess
    {
        RastanAudioEnableImage image;
        uint16_t pc;
    } RastanAudioEnableAccess;

    typedef struct RastanAudioEnableState
    {
        uint16_t music;
        uint16_t soundEffects;
    } RastanAudioEnableState;

    typedef struct RastanAudioEnableSnapshot
    {
        uint16_t music;
        uint16_t soundEffects;
    } RastanAudioEnableSnapshot;

/*
 * Exact historical Pass134 API recovered from the surviving original Drive
 * artifacts. These declarations are retained verbatim at the symbol level.
 */
    RastanAudioEnableState Rastan_AudioEnableBootState(void);
    uint16_t Rastan_AudioEnableToggle(uint16_t word);
    bool Rastan_MusicEnabled(uint16_t word);
    bool Rastan_SoundEffectsEnabled(uint16_t word);
    uint8_t Rastan_MusicPairVolume(uint16_t musicEnableWord, uint8_t pairVolumeMask);
    bool Rastan_AudioEnableIsMusicWriterPc(uint16_t bank, uint16_t pc);
    bool Rastan_AudioEnableIsSfxWriterPc(uint16_t bank, uint16_t pc);
    bool Rastan_AudioEnableIsMusicReaderPc(uint16_t bank, uint16_t pc);
    bool Rastan_AudioEnableIsSfxReaderPc(uint16_t bank, uint16_t pc);
    bool Rastan_AudioEnableIsMusicMutationPc(uint16_t pc);
    bool Rastan_AudioEnableIsSfxMutationPc(uint16_t pc);
    bool Rastan_AudioEnableIsMusicConsumerPc(uint16_t bank, uint16_t pc);
    bool Rastan_AudioEnableIsSfxConsumerPc(uint16_t bank, uint16_t pc);

/* Pass214 restoration API; retained as a compatible superset. */
    void Rastan_AudioEnableBoot(RastanAudioEnableState *state);
    uint16_t Rastan_AudioEnableToggleWord(uint16_t word);
    bool Rastan_AudioEnableIsEnabled(uint16_t word);
    uint8_t Rastan_AudioEnableMusicVolume(uint16_t musicWord, uint8_t requestedVolume);
    void Rastan_AudioEnableEndForce(
    RastanAudioEnableState *state,
    RastanAudioEnableSnapshot *saved);
    void Rastan_AudioEnableEndRestore(
    RastanAudioEnableState *state,
    const RastanAudioEnableSnapshot *saved);

/* Exact instruction-start producer/consumer sets from the clean A/B images. */
    const RastanAudioEnableAccess *Rastan_AudioMusicWriters(size_t *count);
    const RastanAudioEnableAccess *Rastan_AudioMusicReaders(size_t *count);
    const RastanAudioEnableAccess *Rastan_AudioSfxWriters(size_t *count);
    const RastanAudioEnableAccess *Rastan_AudioSfxReaders(size_t *count);

#ifdef __cplusplus
}
#endif

#endif
