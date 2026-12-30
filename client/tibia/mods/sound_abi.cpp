#include "mods/sound_abi.h"

#include "sound/audiobackend.h"
#include "sound/soundcontroller.h"
#include "sound/soundmetadatamanager.h"
#include "sound/soundplayer.h"

#include <QPointer>

#include <algorithm>
#include <map>
#include <memory>
#include <optional>

namespace tibia::mods {

namespace {

/// More sounds at once than an extension has use for; the next ones are refused.
constexpr size_t MaxSounds = 32;

/// One sound: a file, or a sound of CipSoft's bank.
struct ModSound
{
    std::unique_ptr<sound::TAudioSource> file;
    std::unique_ptr<sound::TSoundPlayer> player;

    bool isPlaying() const
    {
        return file ? file->status() == sound::TAudioSource::EStatus::Playing : player->isPlaying();
    }
    void setVolume(const float percent)
    {
        if (file) {
            if (file->volume() != percent)
                file->setVolume(percent);
            return;
        }
        sound::TVolumeModifiers modifiers = player->volumeModifiers();
        modifiers.volume = percent;
        player->setVolumeModifiers(modifiers);
    }
};

QPointer<sound::TSoundController> g_controller;
/// Outlives the players that use its cache.
std::shared_ptr<sound::TSoundManager> g_soundManager;
std::map<uint32_t, ModSound> g_sounds;
uint32_t g_lastHandle = 0;

float percent(const float volume)
{
    return std::clamp(volume, 0.0f, 1.0f) * 100.0f;
}

/// Forgets the sounds that ended; whether one more may start.
bool haveRoom()
{
    std::erase_if(g_sounds, [](const auto& entry) { return !entry.second.isPlaying(); });
    return g_controller && g_sounds.size() < MaxSounds;
}

uint32_t keep(ModSound sound)
{
    g_sounds.emplace(++g_lastHandle, std::move(sound));
    return g_lastHandle;
}

uint32_t playBankSound(const uint16_t soundId, const bool loop, const sound::TVolumeModifiers& modifiers, const float pitch)
{
    if (soundId == 0 || !g_soundManager)
        return 0;
    const std::optional<sound::TPlayableSound> playable = g_soundManager->playableSound(soundId);
    if (!playable || !(playable->isReady() || playable->isLoading()))
        return 0;
    ModSound sound{ .player = std::make_unique<sound::TSoundPlayer>() };
    sound.player->setSound(*playable);
    sound.player->setLooping(loop);
    sound.player->setVolumeModifiers(modifiers);
    sound.player->setPitch(pitch);
    sound.player->play();
    return keep(std::move(sound));
}

uint32_t abiPlayFile(const char* virtualPath, const int loop, const float volume)
{
    if (!virtualPath || !*virtualPath || !haveRoom())
        return 0;
    ModSound sound{ .file = std::make_unique<sound::TAudioSource>() };
    if (!sound.file->openFile(virtualPath))
        return 0;
    sound.file->setLooping(loop != 0);
    sound.file->setVolume(percent(volume));
    sound.file->play();
    return keep(std::move(sound));
}

uint32_t abiPlayEffect(const uint16_t soundEffectId, const float volume)
{
    if (soundEffectId == 0 || !haveRoom())
        return 0;
    sound::TSoundEffectRequest request;
    request.effectId = soundEffectId;
    sound::TSoundEffectParameters parameters = g_controller->effectParameters(request);
    parameters.volumeModifiers.volume = percent(volume);
    return playBankSound(parameters.soundId, false, parameters.volumeModifiers, parameters.pitch);
}

std::optional<sound::TAmbienceStreamMetadata> ambienceStream(const uint16_t id)
{
    if (!g_controller || !g_controller->metadata())
        return {};
    return g_controller->metadata()->ambienceStream(id);
}

uint32_t abiPlayAmbienceLoop(const uint16_t ambienceStreamId, const float volume)
{
    const auto stream = ambienceStream(ambienceStreamId);
    if (!stream || !haveRoom())
        return 0;
    sound::TVolumeModifiers modifiers;
    modifiers.volume = percent(volume);
    return playBankSound(stream->loopingSoundId, true, modifiers, 1.0f);
}

size_t abiAmbienceStreamEffects(const uint16_t ambienceStreamId, QtClientAmbienceEffect* out, const size_t cap)
{
    const auto stream = ambienceStream(ambienceStreamId);
    if (!stream)
        return 0;
    for (size_t i = 0; out && i < std::min(cap, stream->delayedEffects.size()); ++i)
        out[i] = { stream->delayedEffects[i].numericSoundEffectId, stream->delayedEffects[i].delayMs };
    return stream->delayedEffects.size();
}

void abiSetVolume(const uint32_t sound, const float volume)
{
    if (const auto it = g_sounds.find(sound); it != g_sounds.end())
        it->second.setVolume(percent(volume));
}

void abiStop(const uint32_t sound)
{
    g_sounds.erase(sound);
}

const QtClientSoundApiV1 g_soundApi = {
    .play_file = &abiPlayFile,
    .play_effect = &abiPlayEffect,
    .play_ambience_loop = &abiPlayAmbienceLoop,
    .ambience_stream_effects = &abiAmbienceStreamEffects,
    .set_volume = &abiSetVolume,
    .stop = &abiStop,
};

}

const QtClientSoundApiV1* soundApiV1()
{
    return &g_soundApi;
}

void setSoundApiController(sound::TSoundController* controller)
{
    g_sounds.clear();
    g_controller = controller;
    g_soundManager = controller ? controller->soundManager() : nullptr;
    if (!controller)
        return;
    QObject::connect(controller, &QObject::destroyed, [] {
        g_sounds.clear();
        g_soundManager.reset();
    });
    if (!g_soundManager)
        return;
    QObject::connect(g_soundManager.get(), &sound::TSoundManager::playableSoundsChanged, controller, [] {
        for (const auto& [handle, sound] : g_sounds) {
            if (sound.player && sound.player->isWaitingForData())
                sound.player->applySound();
        }
    });
}

}
