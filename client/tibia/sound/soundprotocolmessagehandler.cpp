#include "soundprotocolmessagehandler.h"

#include "sound/soundcontroller.h"

#include <protocol.pb.h>

namespace tibia::sound {

TSoundProtocolMessageHandler::TSoundProtocolMessageHandler(TSoundController* SoundController)
    : cip::tibia::sound::TSoundProtocolMessageHandler(nullptr)
    , m_soundController(SoundController)
{
}

void TSoundProtocolMessageHandler::handleSoundTriggerMessage(const ::tibia::protobuf::protocol::GameserverMessageSoundTrigger& message)
{
    TSoundController* controller = m_soundController;
    if (!controller)
        return;
    switch (message.type()) {
    case 2: {
        TSoundEffectRequest request;
        request.effectId = static_cast<TSoundEffectID>(message.third_sound());
        const TSoundEffectParameters parameters = controller->effectParameters(request);
        if (std::optional<TSoundPlayerToken> token = controller->playSingleShot(parameters))
            controller->keepSingleShot(std::move(*token));
        break;
    }
    case 1:
        controller->setMusicTemplate(static_cast<uint16_t>(message.second_sound()));
        break;
    case 0:
        controller->setAmbienceStream(static_cast<uint16_t>(message.first_sound()));
        break;
    default:
        break;
    }
}

} // namespace tibia::sound
