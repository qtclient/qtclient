#pragma once


#include "game/tgamenotify.h"

#include <appearances/appearancetypefwd.h>
#include "worldmap/coordinates.h"

#include <QColor>
#include <QJsonObject>
#include <QString>

#include <vector>

namespace tibia {
namespace chat {

class TTextStorage;
class TWhiteBlacklist;

/// The Mod's status lines (a client extension). The status line and
/// centre message game actions are chat::TChatGameActionHandler's; the
/// server's talk and text messages go through chat::TChatProtocolMessageHandler.
class TGameMessageHandler
{
public:
    explicit TGameMessageHandler(TTextStorage& texts);
    ~TGameMessageHandler();
    TGameMessageHandler(const TGameMessageHandler&) = delete;
    TGameMessageHandler& operator=(const TGameMessageHandler&) = delete;

    /// The gameWindowShowMessages option.
    void setOptions(const QJsonObject& options);

private:
    void onTextMessage(int mode, const QString& text);

    TTextStorage& m_texts;
    std::vector<tibia::game::SoftHook> m_hooks;

    bool m_showMessages = true;
};

}
}
