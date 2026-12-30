#pragma once

#include <QByteArray>

#include <cstdint>
#include <functional>
#include <string>

namespace tibia::network {

/// qtclient (Mod surface, no CipSoft counterpart): the Mod's extended-opcode
/// transport. A login asks for it in the RSA padding when a Mod listens for
/// extended opcodes (TLoginProtocolMessageHandler::setModTransport); the
/// server opens it with extended opcode 0. Its frames (0x32, opcode, string)
/// are written to the live game server session's connection beside CipSoft's
/// protocol queue, which has no message for them. Mods reach it through
/// protocol::ExtendedOpcodeReader::send; the live session installs it there.
class TModTransport
{
public:
    /// Writes one Mod frame to the session's connection.
    using FrameWriter = std::function<void(const QByteArray& frame)>;

    explicit TModTransport(FrameWriter writer);

    /// The server opened the transport (extended opcode 0) or the session ended it.
    void setOpen(bool open) { m_open = open; }
    bool isOpen() const { return m_open; }
    /// False while the transport is not open.
    bool send(uint8_t opcode, const std::string& buffer) const;

private:
    FrameWriter m_writer;
    bool m_open = false;
};

}
