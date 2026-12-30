#include "effects/effectprotocolmessagehandler.h"

#include "appearances/appearancecategory.h"
#include "worldmap/coordinates.h"
#include "appearances/appearanceinstance.h"
#include "client/magiceffectopacity.h"
#include "effects/effectstorage.h"
#include "clockservice.h"
#include "protocol/protocolciptypes.h"
#include "sound/soundstorage.h"
#include "worldmap/worldmapstorage.h"

#include <tibia/assets/things.h>

#include <protocol.pb.h>

#include <stdexcept>

namespace tibia::effects {

namespace {

using protobuf::protocol::GameserverMessageGraphicalEffects;
using protobuf::protocol::GraphicalEffectAppearanceInstance;
using protobuf::protocol::MissileEffectAppearanceInstance;
using protobuf::protocol::SoundEffectAppearanceInstance;
using protobuf::protocol::GameserverMessageRemoveGraphicalEffect;

worldmap::TWorldMapCoordinate positionOf(const protobuf::protocol::Coordinate& c)
{
    return worldmap::TWorldMapCoordinate(static_cast<int32_t>(c.x()), static_cast<int32_t>(c.y()), static_cast<uint8_t>(c.z()));
}

/// The protocol's effect source (0 to 4); any other value is an error.
uint32_t effectSource(const uint32_t source)
{
    if (source <= 4)
        return source;
    throw std::runtime_error("unhandled enum value");
}

/// The protocol's sound type: 0 plays with the message, 1 and 2 are queued
/// behind it; any other value is an error.
uint32_t soundType(const uint32_t type)
{
    if (type <= 2)
        return type;
    throw std::runtime_error("unhandled enum value");
}

/// The protocol's sound source (0 to 4): a boss's sound plays as a
/// creature's; any other value is an error.
int soundSource(const uint32_t source)
{
    if (source <= 3)
        return static_cast<int>(source);
    if (source == 4)
        return 3;
    throw std::runtime_error("unhandled enum value");
}

/// An effect from a source shown at less than 1% is not created.
bool visible(const uint32_t source)
{
    return client::magicEffectOpacity(static_cast<client::EEffectSource>(effectSource(source))) >= 0.01f;
}

/// Effect `effectId` on `field`; an effect with a delay is wrapped and draws
/// once the delay has passed.
std::shared_ptr<appearances::TEffectInstance> makeEffect(const uint16_t effectId, const worldmap::TWorldMapCoordinate& field,
                                                         const uint8_t source, const qint64 now, const qint64 delay)
{
    if (!appearances::TAppearancesManager::instance().isValidDatId(effectId, appearances::EAppearanceCategory::Effect))
        return nullptr;
    auto effect = appearances::TAppearanceInstanceFactory::installed()->createFieldEffect(effectId, field, source, now);
    if (delay == 0)
        return effect;
    return std::make_shared<appearances::TDelayedEffectInstance>(effect, now, delay);
}

}

TEffectProtocolMessageHandler::TEffectProtocolMessageHandler(std::shared_ptr<TEffectStorage> effectStorage,
                                                             std::shared_ptr<worldmap::TWorldMapStorage> worldMapStorage,
                                                             std::shared_ptr<sound::TSoundStorage> soundStorage,
                                                             std::shared_ptr<shared::IClockService> clockService)
    : m_effectStorage(std::move(effectStorage))
    , m_worldMapStorage(std::move(worldMapStorage))
    , m_soundStorage(std::move(soundStorage))
    , m_clockService(std::move(clockService))
{
}

void TEffectProtocolMessageHandler::handleGraphicalEffectsMessage(const GameserverMessageGraphicalEffects& message)
{
    // qtclient: effects start on the frame clock the renderer animates them with
    // (the session clock of a sessiondump runs on the dump's time base).
    const qint64 now = static_cast<qint64>(tibia::shared::TClockService::frameMillis());
    worldmap::TWorldMapStorage* map = m_worldMapStorage.get();
    std::vector<sound::TSoundToPlay> sounds;
    std::vector<sound::TSoundToPlay> queuedSounds;
    for (const protobuf::protocol::AppearanceInstance& instance : message.effects()) {
        const auto id = static_cast<uint16_t>(instance.id());
        if (instance.HasExtension(GraphicalEffectAppearanceInstance::graphical_effect)) {
            const auto& entry = instance.GetExtension(GraphicalEffectAppearanceInstance::graphical_effect);
            if (!visible(entry.source()))
                continue;
            const worldmap::TWorldMapCoordinate at = positionOf(entry.coordinate());
            if (const auto effect = makeEffect(id, at, static_cast<uint8_t>(entry.source()), now, entry.delay()))
                map->addEffectAppearance(effect, at);
        } else if (instance.HasExtension(MissileEffectAppearanceInstance::missile_effect)) {
            const auto& entry = instance.GetExtension(MissileEffectAppearanceInstance::missile_effect);
            if (!visible(entry.source()) || !appearances::TAppearancesManager::instance().isValidDatId(id, appearances::EAppearanceCategory::Missile))
                continue;
            map->addMissileAppearance(appearances::TAppearanceInstanceFactory::installed()->createMissile(
                id, positionOf(entry.from()), positionOf(entry.to()), static_cast<uint8_t>(entry.source()), now));
        } else if (instance.HasExtension(SoundEffectAppearanceInstance::sound_effect)) {
            const auto& entry = instance.GetExtension(SoundEffectAppearanceInstance::sound_effect);
            // The main sound has type 0; a secondary sound carries its type.
            const uint32_t type = soundType(entry.sound_enum());
            const sound::TSoundToPlay toPlay{ static_cast<uint16_t>(entry.sound_id()), positionOf(entry.coordinate()),
                                              soundSource(entry.source()), now };
            (type == 0 ? sounds : queuedSounds).push_back(toPlay);
        }
    }
    // The message's sounds of type 0 play together; the others are queued
    // behind them (only when the message has sounds to play now).
    if (!sounds.empty() && m_soundStorage) {
        m_soundStorage->setSoundsToPlay(std::move(sounds), now);
        if (!queuedSounds.empty())
            m_soundStorage->queueSoundsToPlay(std::move(queuedSounds), now);
    }
}

void TEffectProtocolMessageHandler::handleRemoveGraphicalEffectMessage(const GameserverMessageRemoveGraphicalEffect& message)
{
    const auto& effect = message.effect().GetExtension(GraphicalEffectAppearanceInstance::graphical_effect);
    m_effectStorage->remove(static_cast<uint16_t>(message.effect().id()), positionOf(effect.coordinate()));
}

}
