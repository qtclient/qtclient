#pragma once

#include "input/gameactiondispatch.h"
#include "input/eventfilters.h"
#include "input/gameaction.h"

#include <cip_gen.h>

#include <QPointer>
#include <QQuickItem>
#include <QTimer>

#include <functional>
#include <memory>
#include <utility>
#include <vector>

class QQmlEngine;
class QQuickItem;

namespace tibia {
namespace input {
class TEventFilterManager;
class TGameActionMapper;
}
}

namespace tibia {
namespace gamewindow {

/// One line of a context menu (CIP: TContextMenuEntryItem, ctor).
class TContextMenuEntryItem final : public cip::tibia::gamewindow::TContextMenuEntryItem
{
    Q_OBJECT
public:
    TContextMenuEntryItem(const QString& text, const QString& shortcut, bool separator, QObject* parent = nullptr);

    /// CIP.
    void setCheckable(bool checkable) { m_checkable = checkable; }
    void setChecked(bool checked) { m_checked = checked; }
    /// Mods' entries that can't be chosen now: greyed out.
    void setDisabled() { m_styleType = QStringLiteral("Disabled"); }
};

/// The context menu (CIP: TContextMenuController, ctor , the root
/// context's tibiaContextMenuController): ContextMenuTemplate.qml in a
/// TibiaMouseShield over the window. A click outside, Escape or an entry
/// closes it; while it is open every key press is swallowed. It opens on the
/// next event loop pass (onAsyncShow), at the mouse, flipped left or up where
/// it would leave the window.
class TContextMenuController final : public cip::tibia::gamewindow::TContextMenuController
{
    Q_OBJECT
public:
    /// CIP: the menu's items over `root`; it shows and hides through
    /// `eventFilterManager`.
    TContextMenuController(QQmlEngine* engine, QQuickItem* root, std::shared_ptr<input::TEventFilterManager> eventFilterManager,
                           QObject* parent = nullptr);
    ~TContextMenuController() override;

    static TContextMenuController* instance();
    /// CIP: the process-wide context menu over `root` (replaces the previous
    /// one).
    static void createInstance(QQmlEngine* engine, QQuickItem* root, std::shared_ptr<input::TEventFilterManager> eventFilterManager);
    /// CIP: releases the process-wide context menu.
    static void resetInstance();

    /// CIP : one entry per action (CONTEXT_MENU_SEPARATOR is a
    /// separator); the first action a Shift, Ctrl or Alt left click would run
    /// in `context` shows that modifier. An entry publishes its action.
    void showGameActions(const input::TGameActionList& actions, int context, const input::TGameActionMapper& mapper);

    /// product product entries (the Lua client's menu hooks): `extension` runs after
    /// showGameActions' own entries, before the menu opens, while `owner` lives, and adds
    /// entries with addCustomEntry / addCustomSeparator.
    using GameActionsExtension = std::function<void(const input::TGameActionList& actions, int context, TContextMenuController& menu)>;
    void addGameActionsExtension(QObject* owner, GameActionsExtension extension);

    /// The entry text for an action (CIP:); some actions also
    /// set `shortcut`.
    static QString labelOf(const input::IGameAction& pGameAction, QString& shortcut);

    /// A menu its owner builds entry by entry (CIP: clear,
    /// add entry, separator, show).
    void beginCustomMenu() { clear(); }
    TContextMenuEntryItem* addCustomEntry(const QString& text, const QString& shortcut = {}) { return addEntry(text, shortcut); }
    void addCustomSeparator() { addSeparator(); }
    void showCustomMenu() { requestShow(); }

    /// CHANGE_CONTEXT_MENU_ENABLED (CIP handleGameAction): a
    /// disabled menu never opens (the tutorial turns it off).
    void setEnabled(bool enabled) { m_enabled = enabled; }
    bool isEnabled() const { return m_enabled; }
    /// A menu is open (its item exists and is visible); the world map asks
    /// before it reacts to the mouse.
    bool isShown() const { return m_menu && m_menu->isVisible(); }

public Q_SLOTS:
    void onRequestClose() override;
    void onAsyncShow() override;
    void onCalculatePosition() override;

public:
    /// CIP : cut, copy, paste, delete and select all for a text field.
    Q_INVOKABLE void showContextMenuForTextInputQmlItem(QObject* textInput) override;

private:
    /// CIP .
    void clear();
    /// CIP : never first and never twice in a row.
    void addSeparator();
    /// CIP : the entry closes the menu when triggered.
    TContextMenuEntryItem* addEntry(const QString& text, const QString& shortcut = {});
    void requestShow();

    QPointer<QQuickItem> m_root;
    std::shared_ptr<input::TEventFilterManager> m_eventFilterManager;
    QPointer<QQuickItem> m_shield;
    QPointer<QQuickItem> m_menu;
    QTimer m_showTimer;
    bool m_enabled = true;
    std::vector<std::pair<QPointer<QObject>, GameActionsExtension>> m_extensions;

public Q_SLOTS:
    /// The router's game actions (CIP: handleGameAction; connected to
    /// publishGameActionInternal).
    void handleGameAction(const ::tibia::input::IGameActionPtr& pGameAction)
    {
        m_gameActions.handle(pGameAction);
    }

private:
    ::tibia::input::TGameActionDispatch m_gameActions;
};

}
}
