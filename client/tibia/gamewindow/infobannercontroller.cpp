#include "gamewindow/infobannercontroller.h"

#include "assets/things.h"
#include "config/clientoptions.h"
#include "cyclopedia/cyclopediaciptypes.h"
#include "cyclopedia/cyclopediamapdata.h"
#include "game/gamesessionbase.h"
#include "input/gameaction.h"
#include "spells/spellinfostorage.h"

#include <QJsonObject>
#include <QVariantMap>

#include <variant>

namespace tibia::gamewindow {

// dialogmanager.cpp: an item of `qmlFile` under `parentItem`, owned by `owner`.
QQuickItem* createItem(QQmlEngine* engine, const QString& qmlFile, QQuickItem* parentItem, QObject* owner, const QVariantMap& properties);

namespace {

using TBannerType = cip::tibia::qmlcomponents::enums::EInfoBannerType;
using TGameEvent = input::gameactions::TGameActionGameEvent;

QString raceName(const uint16_t RaceId)
{
    return cyclopedia::capitalizeWords(
        QString::fromStdString(appearances::TAppearancesManager::instance().getRaceData(RaceId).name));
}

/// The charinfo_skill_* name of a skill up's skill; empty for an unknown value.
QString skillName(const int Skill)
{
    static const QStringList names = { QStringLiteral("unknown"),   QStringLiteral("magic"), QStringLiteral("sword"),
                                       QStringLiteral("club"),      QStringLiteral("axe"),   QStringLiteral("fist"),
                                       QStringLiteral("distance"),  QStringLiteral("shielding"),
                                       QStringLiteral("fishing") };
    return names.value(Skill);
}

QString outfitPartName(const int Part)
{
    static const QStringList names = { QStringLiteral("outfit"), QStringLiteral("addon1"), QStringLiteral("addon2"),
                                       QStringLiteral("mount") };
    return names.value(Part);
}

}

TInfoBannerController::TInfoBannerController(config::TClientOptions* ClientOptions, QQmlEngine* Engine, QQuickItem* ParentItem,
                                             QQuickItem* MapWindowPane, QObject* parent)
    : cip::tibia::gamewindow::TInfoBannerController(parent)
    , m_clientOptions(ClientOptions)
    , m_engine(Engine)
    , m_parentItem(ParentItem)
    , m_mapWindowPane(MapWindowPane)
{
    createInfoBannerWrapper();
    if (!m_clientOptions)
        return;
    connect(m_clientOptions, &config::TClientOptions::optionChanged, this, [this](const config::EClientOption id) {
        if (id == config::EClientOption::gameWindowShowInfoBanner)
            onShowInfoBannerOptionChanged();
    });
    onShowInfoBannerOptionChanged();
}

void TInfoBannerController::createInfoBannerWrapper()
{
    if (m_infoBannerWrapper)
        return;
    m_infoBannerWrapper =
        createItem(m_engine, QStringLiteral("tutorial/InfoBannerWrapper.qml"), m_parentItem, this,
                   { { QStringLiteral("controller"), QVariant::fromValue<QObject*>(this) } });
}

QQuickItem* TInfoBannerController::mapWindowPane()
{
    return m_mapWindowPane;
}

void TInfoBannerController::onShowInfoBannerOptionChanged()
{
    if (!m_clientOptions)
        return;
    m_showInfoBanner = m_clientOptions->boolOption(config::EClientOption::gameWindowShowInfoBanner);
    if (!m_showInfoBanner)
        Q_EMIT clearInfoBannerQueue();
}

void TInfoBannerController::connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession)
{
    m_gameSession = GameSession;
    if (const auto* session = dynamic_cast<const game::TGameSessionBase*>(m_gameSession.get()))
        m_cyclopediaMapStorage = session->cyclopediaMapStorage();
}

void TInfoBannerController::handleGameAction(const input::IGameActionPtr& pGameAction)
{
    if (pGameAction->gameActionType() != input::EGameAction::GAME_EVENT || !m_showInfoBanner)
        return;
    const auto* gameEvent = dynamic_cast<const TGameEvent*>(pGameAction.get());
    std::visit([this](const auto& Event) { showBanner(Event); }, gameEvent->event());
}

void TInfoBannerController::showBanner(const TGameEvent::TSimple& Event)
{
    switch (Event.event) {
    case 9:
        Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeAutoAttackSpamming, QJsonObject());
        break;
    case 10:
        Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeCapacityWarning, QJsonObject());
        break;
    case 11:
        Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeOutOfAmmunition, QJsonObject());
        break;
    case 12:
        Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeAdjacentTargetAttacked, QJsonObject());
        break;
    case 13:
        Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeOutOfSoulpoints, QJsonObject());
        break;
    case 14:
        Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeLeaveNewhaven, QJsonObject());
        break;
    case 15:
        Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeWeeklyTaskAnyCreatureFinished, QJsonObject());
        break;
    case 16:
        Q_EMIT showInfoBanner(TBannerType::InfoBannerTypePromotionUnlocked, QJsonObject());
        break;
    default:
        break;
    }
}

void TInfoBannerController::showBanner(const TGameEvent::TAchievement& Event)
{
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeAchievement,
                          QJsonObject{ { QStringLiteral("name"), QString::fromLatin1(Event.name) } });
}

void TInfoBannerController::showBanner(const TGameEvent::TTitle& Event)
{
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeTitle,
                          QJsonObject{ { QStringLiteral("name"), QString::fromLatin1(Event.name) } });
}

void TInfoBannerController::showBanner(const TGameEvent::TLevelUp& Event)
{
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeLevelUp, QJsonObject{ { QStringLiteral("level"), Event.level } });
}

void TInfoBannerController::showBanner(const TGameEvent::TSkillUp& Event)
{
    QJsonObject data{ { QStringLiteral("level"), Event.level } };
    if (const QString skill = skillName(Event.skill); !skill.isEmpty())
        data[QStringLiteral("skill")] = skill;
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeSkillUp, data);
}

void TInfoBannerController::showBanner(const TGameEvent::TBestiaryProgress& Event)
{
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeBestiaryProgress,
                          QJsonObject{ { QStringLiteral("raceid"), Event.raceId },
                                       { QStringLiteral("stage"), Event.progress },
                                       { QStringLiteral("name"), raceName(Event.raceId) } });
}

void TInfoBannerController::showBanner(const TGameEvent::TBosstiaryProgress& Event)
{
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeBosstiaryProgress,
                          QJsonObject{ { QStringLiteral("raceid"), Event.raceId },
                                       { QStringLiteral("stage"), Event.progress },
                                       { QStringLiteral("name"), raceName(Event.raceId) } });
}

void TInfoBannerController::showBanner(const TGameEvent::TQuestProgress& Event)
{
    QJsonObject data{ { QStringLiteral("name"), QString::fromLatin1(Event.questName) } };
    if (Event.state == 0)
        data[QStringLiteral("progress")] = QStringLiteral("started");
    else if (Event.state == 1)
        data[QStringLiteral("progress")] = QStringLiteral("completed");
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeQuestProgress, data);
}

void TInfoBannerController::showBanner(const TGameEvent::TOutfitPartUnlocked& Event)
{
    QJsonObject data{ { QStringLiteral("outfitid"), Event.outfitId },
                      { QStringLiteral("name"), QString::fromLatin1(Event.name) } };
    if (const QString type = outfitPartName(Event.part); !type.isEmpty())
        data[QStringLiteral("type")] = type;
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeOutfitPartUnlocked, data);
}

void TInfoBannerController::showBanner(const TGameEvent::TWeaponProficiency& Event)
{
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeWeaponProficency,
                          QJsonObject{ { QStringLiteral("objectid"), Event.objectId },
                                       { QStringLiteral("name"), QString::fromLatin1(Event.name) } });
}

void TInfoBannerController::showBanner(const TGameEvent::TBountyTaskFinished& Event)
{
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeBountyTaskFinished,
                          QJsonObject{ { QStringLiteral("raceid"), Event.raceId },
                                       { QStringLiteral("name"), raceName(Event.raceId) } });
}

void TInfoBannerController::showBanner(const TGameEvent::TWeeklyTaskSpecificCreatureFinished& Event)
{
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeWeeklyTaskSpecificCreatureFinished,
                          QJsonObject{ { QStringLiteral("raceid"), Event.raceId },
                                       { QStringLiteral("name"), raceName(Event.raceId) } });
}

void TInfoBannerController::showBanner(const TGameEvent::TSpellUnlocked& Event)
{
    const spells::TSpellInfo* spell = spells::TSpellInfoStorage::instance()->spell(static_cast<uint16_t>(Event.spellId));
    if (!spell)
        return;
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeSpellUnlocked,
                          QJsonObject{ { QStringLiteral("spellName"), spell->name },
                                       { QStringLiteral("spellIcon"), spells::TSpellInfoStorage::iconUrl(*spell) } });
}

void TInfoBannerController::showBanner(const TGameEvent::TLeaderMonsterKilled& Event)
{
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeLeaderMonsterKilled,
                          QJsonObject{ { QStringLiteral("raceid"), Event.raceId },
                                       { QStringLiteral("charmpoints"), static_cast<int>(Event.charmPoints) } });
}

void TInfoBannerController::showBanner(const TGameEvent::TSubAreaUnlocked& Event)
{
    if (!m_cyclopediaMapStorage)
        return;
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeSubAreaUnlocked,
                          QJsonObject{ { QStringLiteral("subAreaName"),
                                         m_cyclopediaMapStorage->subAreaName(static_cast<quint16>(Event.subAreaId)) } });
}

void TInfoBannerController::showBanner(const TGameEvent::TAreaUnlocked& Event)
{
    if (!m_cyclopediaMapStorage)
        return;
    Q_EMIT showInfoBanner(TBannerType::InfoBannerTypeAreaUnlocked,
                          QJsonObject{ { QStringLiteral("areaName"),
                                         m_cyclopediaMapStorage->areaName(static_cast<quint16>(Event.areaId)) } });
}

}
