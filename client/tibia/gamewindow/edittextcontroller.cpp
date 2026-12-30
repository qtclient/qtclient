#include "edittextcontroller.h"

#include "appearances/appearancecategory.h"
#include "appearances/appearanceinstance.h"
#include "game/gameciptypes.h"
#include "game/gamesessionbase.h"
#include "input/gameaction.h"

#include <tibia/appearances/appearancetype.h>
#include <tibia/assets/things.h>

#include <protocol.pb.h>

namespace tibia::gamewindow {

namespace {

/// CIP .
QString itemTextDescription(const QString& author, const QString& date, const bool hasText, const bool editable)
{
    QString description;
    if (!hasText)
        description = qtTrId(editable ? "edit_text_writable" : "edit_text_unwritable");
    else if (author.isEmpty())
        description = qtTrId("edit_text_no_author");
    else if (!date.isEmpty())
        description = qtTrId("edit_text_name_plus_date").arg(author, date);
    else
        description = qtTrId("edit_text_name_only").arg(author);
    if (editable)
        description.append(QLatin1Char('\n') + qtTrId("edit_text_enter_new_text"));
    return description;
}

}

void TEditTextUIData::set(const QString& caption, const QString& description, const QString& text, const bool editable, const int maxLength,
                          const uint objectId, const bool phishingWarning, const bool recentlyTradedWarning, const bool reportButton)
{
    m_dialogCaption = caption;
    m_editDescription = description;
    m_editText = text;
    m_textIsEditable = editable;
    m_maximumEditTextLength = maxLength;
    m_hasDisplaySprite = objectId != 0;
    m_objectID = objectId;
    m_objectCount = objectId != 0 ? 1 : 0;
    m_showPhishingWarning = phishingWarning;
    m_showRecentlyTradedWarning = recentlyTradedWarning;
    m_showReportButton = reportButton;
}

TEditTextController::TEditTextController(QQmlEngine* engine, QQuickItem* dialogParentItem, QObject* parent)
    : TDialogController(QStringLiteral("EditTextDialog.qml"), engine, dialogParentItem, parent)
{
    m_modelData = &m_data;
}

void TEditTextController::connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession)
{
    dialog()->close();
    for (const QMetaObject::Connection& connection : m_gameSessionConnections)
        disconnect(connection);
    m_gameSessionConnections.clear();
    m_gameSession = GameSession;
    const auto* session = dynamic_cast<const game::TGameSessionBase*>(m_gameSession.get());
    if (!session)
        return;
    game::TEditTextProtocolMessageHandler* handler = session->editTextProtocolMessageHandler().get();
    m_gameSessionConnections.push_back(
        connect(handler, &game::TEditTextProtocolMessageHandler::requestEditTextDialog, this, &TEditTextController::showItemText));
    m_gameSessionConnections.push_back(
        connect(handler, &game::TEditTextProtocolMessageHandler::requestEditListDialog, this, &TEditTextController::showEditList));
    m_gameSessionConnections.push_back(connect(handler, &game::TEditTextProtocolMessageHandler::requestEditGuildMessageDialog, this,
                                               &TEditTextController::showEditGuildMessageDialog));
}

void TEditTextController::showItemText(const uint32_t id, const QString& text, const int maxLength,
                                       const std::shared_ptr<appearances::TObjectAppearanceInstance>& object, const QString& author,
                                       const bool recentlyTraded, const QString& date)
{
    const uint itemId = object ? object->id() : 0;
    bool editable = false;
    bool reportable = false;
    const auto* session = dynamic_cast<const game::TGameSessionBase*>(m_gameSession.get());
    const appearances::TAppearancesManager* appearancesManager = session ? session->appearancesManager().get() : nullptr;
    if (appearancesManager && appearancesManager->isValidDatId(itemId, appearances::EAppearanceCategory::Object)) {
        if (const TAppearanceTypePtr type = appearancesManager->findAppearanceType(appearances::EAppearanceCategory::Object, itemId)) {
            editable = type->isWritable() || (type->isWritableOnce() && text.isEmpty());
            reportable = type->isReportable();
        }
    }
    const bool stampedLetter = appearancesManager && itemId != 0 && itemId == appearancesManager->getStampedLetterId();
    m_mode = EMode::ItemText;
    m_id = id;
    m_doorId = 0;
    m_author = author;
    m_data.set(qtTrId(editable ? "edit_text_caption" : "edit_text_show_text"), itemTextDescription(author, date, !text.isEmpty(), editable),
               text, editable, maxLength, itemId, stampedLetter && !author.isEmpty(), recentlyTraded,
               reportable && !text.isEmpty() && !author.isEmpty());
    reopen();
}

void TEditTextController::showEditList(const uint32_t id, const uint8_t doorId, const QString& text)
{
    m_mode = EMode::EditList;
    m_id = id;
    m_doorId = doorId;
    m_author.clear();
    m_data.set(qtTrId("edit_text_edit_list"), qtTrId("edit_text_one_per_line"), text, true, 1999);
    reopen();
}

/// CIP — guild Motd edit; OK calls submitNewText → editGuildMessage.
void TEditTextController::showEditGuildMessageDialog(const QString& Text)
{
    m_mode = EMode::GuildMessage;
    m_id = 0;
    m_doorId = 0;
    m_author.clear();
    m_data.set(qtTrId("edit_text_caption"), QString(), Text, true, 255);
    reopen();
}

/// CIP .
void TEditTextController::showReadOnlyText(const QString& DialogCaption, const QString& Text)
{
    m_mode = EMode::ItemText;
    m_id = 0;
    m_doorId = 0;
    m_author.clear();
    m_data.set(DialogCaption, {}, Text, false, Text.size());
    reopen();
}

/// CIP .
void TEditTextController::submitNewText(const QString& NewText)
{
    dialog()->close();
    const auto* session = dynamic_cast<const game::TGameSessionBase*>(m_gameSession.get());
    if (!session)
        return;
    game::TEditTextProtocolMessageHandler* handler = session->editTextProtocolMessageHandler().get();
    switch (m_mode) {
        case EMode::ItemText: {
            ::tibia::protobuf::protocol::GameclientMessageEditText message;
            message.set_window_id(m_id);
            message.set_text(NewText.toStdString());
            Q_EMIT handler->sendEditText(message);
            break;
        }
        case EMode::EditList: {
            ::tibia::protobuf::protocol::GameclientMessageEditList message;
            message.set_window_id(m_id);
            message.set_text(NewText.toStdString());
            message.set_list_type(m_doorId);
            Q_EMIT handler->sendEditList(message);
            break;
        }
        case EMode::GuildMessage: {
            ::tibia::protobuf::protocol::GameclientMessageEditGuildMessage message;
            message.set_text(NewText.toStdString());
            Q_EMIT handler->sendEditGuildMessage(message);
            break;
        }
    }
}

/// CIP .
void TEditTextController::abortEditing()
{
    dialog()->close();
}

/// CIP .
void TEditTextController::reportText()
{
    Q_EMIT publishGameAction(std::make_shared<input::TGameActionReportText>(m_author, static_cast<int>(m_id), m_data.editText()));
}

void TEditTextController::reopen()
{
    dialog()->close();
    dialog()->show();
}

}
