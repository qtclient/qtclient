#pragma once

#include "input/gameaction.h"

#include <cip_gen.h>

#include <QPointer>
#include <QQuickItem>

class QQmlEngine;

#include <memory>

namespace tibia::config {
class TClientOptions;
}

namespace tibia::cyclopedia {
class TCyclopediaMapStorage;
}

namespace tibia::game {
class IGameSession;
}

namespace tibia::gamewindow {

/// The info banners over the map window (CIP: TInfoBannerController): makes
/// tutorial/InfoBannerWrapper.qml (its `controller` is this) under the parent
/// item; QML shows the banners of showInfoBanner, one per game event of the
/// server. Turning the "show info
/// banner" option off clears the queued banners.
class TInfoBannerController final : public cip::tibia::gamewindow::TInfoBannerController
{
    Q_OBJECT
public:
    /// `ParentItem`: the wrapper item's parent; `MapWindowPane`: what QML asks
    /// mapWindowPane for. Reads the option at once (off clears the queue).
    TInfoBannerController(config::TClientOptions* ClientOptions, QQmlEngine* Engine, QQuickItem* ParentItem, QQuickItem* MapWindowPane,
                          QObject* parent = nullptr);

    Q_INVOKABLE QQuickItem* mapWindowPane() override;
    /// CIP: keeps the current session and its Cyclopedia map storage (null:
    /// none; the previous storage stays).
    void connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession);

public Q_SLOTS:
    /// CIP: a game event shows its banner, unless the option is off.
    void handleGameAction(const tibia::input::IGameActionPtr& pGameAction);
    /// Reads the option; off clears the queue.
    void onShowInfoBannerOptionChanged();

private:
    /// The wrapper item, made once.
    void createInfoBannerWrapper();
    void showBanner(const input::gameactions::TGameActionGameEvent::TSimple& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TAchievement& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TTitle& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TLevelUp& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TSkillUp& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TBestiaryProgress& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TBosstiaryProgress& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TQuestProgress& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TOutfitPartUnlocked& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TWeaponProficiency& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TBountyTaskFinished& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TWeeklyTaskSpecificCreatureFinished& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TSpellUnlocked& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TLeaderMonsterKilled& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TSubAreaUnlocked& Event);
    void showBanner(const input::gameactions::TGameActionGameEvent::TAreaUnlocked& Event);

    config::TClientOptions* m_clientOptions;
    QQmlEngine* m_engine;
    QPointer<QQuickItem> m_parentItem;
    QPointer<QQuickItem> m_mapWindowPane;
    QPointer<QQuickItem> m_infoBannerWrapper;
    bool m_showInfoBanner = true;
    std::shared_ptr<game::IGameSession> m_gameSession;
    std::shared_ptr<cyclopedia::TCyclopediaMapStorage> m_cyclopediaMapStorage;
};

}
