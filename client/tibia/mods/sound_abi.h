#pragma once

#include "qtclient/abi/sound_api.h"

namespace tibia::sound {
class TSoundController;
}

namespace tibia::mods {

/// The Mod API's sound table (sound_api.h).
const QtClientSoundApiV1* soundApiV1();
/// The game client's sound controller, whose sound bank the table plays from. Its sounds end
/// with it.
void setSoundApiController(sound::TSoundController* controller);

}
