#pragma once

/// Mod-facing JSON extended-opcode send (CIP S/P/E chunking).
/// Prefer this over `#include "network/extendedopcoderouter.h"`.

#include "tibia/protocol/extendedopcode.h"

#include <QJsonValue>

#include <cstdint>

namespace tibia {
namespace protocol {

/// ISO-8859-1 on the wire (servers decode strings as such); chunks at 65000 bytes.
bool sendExtendedJsonOpcode(uint8_t opcode, const QJsonValue& data);

}
}
