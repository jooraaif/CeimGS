/*
 CeimGS - Audio enable state

 Manage native music and sound enable state.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_audio_enable_state.h"

static const RastanAudioEnableAccess kMusicWriters[] =
{
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0x004Fu },
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0x0257u },
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0xC6BDu },
    { RAST_AUDIO_ENABLE_IMAGE_END, 0x0016u },
    { RAST_AUDIO_ENABLE_IMAGE_END, 0x00E6u }
};

static const RastanAudioEnableAccess kMusicReaders[] =
{
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0x0251u },
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0xC6B6u },
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0xC8DFu },
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN2, 0x0CA3u },
    { RAST_AUDIO_ENABLE_IMAGE_END, 0x000Au }
};

static const RastanAudioEnableAccess kSfxWriters[] =
{
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0x004Cu },
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0x0213u },
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0xC6B0u },
    { RAST_AUDIO_ENABLE_IMAGE_END, 0x0012u },
    { RAST_AUDIO_ENABLE_IMAGE_END, 0x00EBu }
};

static const RastanAudioEnableAccess kSfxReaders[] =
{
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0x020Du },
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0x0816u },
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0xC6A9u },
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN1, 0xC8F5u },
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN2, 0x008Au },
    { RAST_AUDIO_ENABLE_IMAGE_RASTAN2, 0x01B4u },
    { RAST_AUDIO_ENABLE_IMAGE_END, 0x0005u }
};

void Rastan_AudioEnableBoot(RastanAudioEnableState *state)
{
    if (!state)
        return;
    state->soundEffects = RAST_AUDIO_ENABLED_WORD;
    state->music = RAST_AUDIO_ENABLED_WORD;
}

uint16_t Rastan_AudioEnableToggleWord(uint16_t word)
{
    return (uint16_t)(word ^ RAST_AUDIO_ENABLED_WORD);
}

bool Rastan_AudioEnableIsEnabled(uint16_t word)
{
    return word != RAST_AUDIO_DISABLED_WORD;
}

uint8_t Rastan_AudioEnableMusicVolume(uint16_t musicWord, uint8_t requestedVolume)
{
    return (uint8_t)((uint8_t)musicWord & requestedVolume);
}

void Rastan_AudioEnableEndForce(
    RastanAudioEnableState *state,
    RastanAudioEnableSnapshot *saved)
{
    if (!state || !saved)
        return;
    saved->soundEffects = state->soundEffects;
    saved->music = state->music;
    state->soundEffects = RAST_AUDIO_ENABLED_WORD;
    state->music = RAST_AUDIO_ENABLED_WORD;
}

void Rastan_AudioEnableEndRestore(
    RastanAudioEnableState *state,
    const RastanAudioEnableSnapshot *saved)
{
    if (!state || !saved)
        return;
    state->music = saved->music;
    state->soundEffects = saved->soundEffects;
}

static const RastanAudioEnableAccess *publish(
    const RastanAudioEnableAccess *accesses,
    size_t n,
    size_t *count)
{
    if (count)
        * count = n;
    return accesses;
}

const RastanAudioEnableAccess *Rastan_AudioMusicWriters(size_t *count)
{
    return publish(kMusicWriters, sizeof(kMusicWriters) / sizeof(kMusicWriters[0]), count);
}

const RastanAudioEnableAccess *Rastan_AudioMusicReaders(size_t *count)
{
    return publish(kMusicReaders, sizeof(kMusicReaders) / sizeof(kMusicReaders[0]), count);
}

const RastanAudioEnableAccess *Rastan_AudioSfxWriters(size_t *count)
{
    return publish(kSfxWriters, sizeof(kSfxWriters) / sizeof(kSfxWriters[0]), count);
}

const RastanAudioEnableAccess *Rastan_AudioSfxReaders(size_t *count)
{
    return publish(kSfxReaders, sizeof(kSfxReaders) / sizeof(kSfxReaders[0]), count);
}


/* Pass215: exact historical Pass134 API, recovered from the surviving original. */
static uint16_t image_bank(RastanAudioEnableImage image)
{
    switch (image)
    {
    case RAST_AUDIO_ENABLE_IMAGE_RASTAN1: return RAST_AUDIO_RESIDENT_BANK;
    case RAST_AUDIO_ENABLE_IMAGE_RASTAN2: return RAST_AUDIO_ENGINE_BANK;
    case RAST_AUDIO_ENABLE_IMAGE_END: return RAST_AUDIO_END_BANK;
    default: return 0xFFFFu;
    }
}

static bool contains_bank_pc(
    const RastanAudioEnableAccess *accesses,
    size_t n,
    uint16_t bank,
    uint16_t pc)
{
    size_t i;
    for (i = 0; i < n; ++i)
    {
        if (image_bank(accesses[i].image) == bank && accesses[i].pc == pc)
            return true;
    }
    return false;
}

static const uint16_t kMusicMutationPcs[] =
{
    0x004Fu, 0x0251u, 0x0257u, 0xC6B6u, 0xC6BDu
};
static const uint16_t kSfxMutationPcs[] =
{
    0x004Cu, 0x020Du, 0x0213u, 0xC6A9u, 0xC6B0u
};

static bool contains_pc(const uint16_t *pcs, size_t n, uint16_t pc)
{
    size_t i;
    for (i = 0; i < n; ++i)
    {
        if (pcs[i] == pc)
            return true;
    }
    return false;
}

RastanAudioEnableState Rastan_AudioEnableBootState(void)
{
    RastanAudioEnableState state;
    Rastan_AudioEnableBoot(&state);
    return state;
}

uint16_t Rastan_AudioEnableToggle(uint16_t word)
{
    return Rastan_AudioEnableToggleWord(word);
}

bool Rastan_MusicEnabled(uint16_t word)
{
    return Rastan_AudioEnableIsEnabled(word);
}

bool Rastan_SoundEffectsEnabled(uint16_t word)
{
    return Rastan_AudioEnableIsEnabled(word);
}

uint8_t Rastan_MusicPairVolume(uint16_t musicEnableWord, uint8_t pairVolumeMask)
{
    return Rastan_AudioEnableMusicVolume(musicEnableWord, pairVolumeMask);
}

bool Rastan_AudioEnableIsMusicWriterPc(uint16_t bank, uint16_t pc)
{
    return contains_bank_pc(
        kMusicWriters, sizeof(kMusicWriters) / sizeof(kMusicWriters[0]), bank, pc);
}

bool Rastan_AudioEnableIsSfxWriterPc(uint16_t bank, uint16_t pc)
{
    return contains_bank_pc(
        kSfxWriters, sizeof(kSfxWriters) / sizeof(kSfxWriters[0]), bank, pc);
}

bool Rastan_AudioEnableIsMusicReaderPc(uint16_t bank, uint16_t pc)
{
    return contains_bank_pc(
        kMusicReaders, sizeof(kMusicReaders) / sizeof(kMusicReaders[0]), bank, pc);
}

bool Rastan_AudioEnableIsSfxReaderPc(uint16_t bank, uint16_t pc)
{
    return contains_bank_pc(
        kSfxReaders, sizeof(kSfxReaders) / sizeof(kSfxReaders[0]), bank, pc);
}

bool Rastan_AudioEnableIsMusicMutationPc(uint16_t pc)
{
    return contains_pc(
        kMusicMutationPcs, sizeof(kMusicMutationPcs) / sizeof(kMusicMutationPcs[0]), pc);
}

bool Rastan_AudioEnableIsSfxMutationPc(uint16_t pc)
{
    return contains_pc(
        kSfxMutationPcs, sizeof(kSfxMutationPcs) / sizeof(kSfxMutationPcs[0]), pc);
}

bool Rastan_AudioEnableIsMusicConsumerPc(uint16_t bank, uint16_t pc)
{
    return Rastan_AudioEnableIsMusicReaderPc(bank, pc);
}

bool Rastan_AudioEnableIsSfxConsumerPc(uint16_t bank, uint16_t pc)
{
    return Rastan_AudioEnableIsSfxReaderPc(bank, pc);
}
