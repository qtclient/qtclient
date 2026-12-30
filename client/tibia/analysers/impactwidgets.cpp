#include "impactwidgets.h"

#include "analysers/analyserwidgets.h"
#include "config/sidebaroptions.h"
#include "game/gamesessionbase.h"
#include "config/characterconfigurationmanager.h"
#include "creatures/creaturestorage.h"
#include "game/currentgamesession.h"
#include "gamewindow/contextmenucontroller.h"
#include "gamewindow/genericentertextdialogcontroller.h"
#include "input/gameaction.h"

#include <tibia/game/gamenotify.h>

#include <QDateTime>
#include <QJsonObject>
#include <QLocale>
#include <QQuickItem>
#include <QVector2D>

#include <algorithm>
#include <cmath>
#include "cyclopedia/cyclopediaciptypes.h"
#include "game/gameciptypes.h"

namespace tibia::analysers {

namespace {

using A = input::EGameAction;

bool isPremiumPlayer(const game::TPremiumTimeStorage* premium)
{
    return premium && premium->isPremium();
}

QString percentString(const double fraction) { return QString::number(fraction * 100.0, 'f', 1); }

/// A per second value, rounded up and cut to 32 bits.
QString rateString(const double value) { return format::multi(static_cast<quint32>(static_cast<qint64>(std::ceil(value)))); }

/// The store's premium page (OPEN_STORE 1 / 0).
input::IGameActionPtr premiumStoreAction()
{
    auto action = std::make_shared<input::TGameActionOpenStore>(store::TStoreOpenParameters{.openAction = store::OPEN_PREMIUM_OR_BOOSTS, .premiumDetail = 0});
    return action;
}

input::IGameActionPtr copyToClipboardAction(const QString& text)
{
    return std::make_shared<input::TGameActionCopyTrustedTextToClipboard>(text);
}

QJsonObject readOptions(config::TSidebarOptions* options, const char* key)
{
    return options ? options->section(QLatin1String(key)).toObject() : QJsonObject{};
}

template <class Widget>
void applyContentHeight(Widget* widget, config::TSidebarOptions* options, const char* key)
{
    const QJsonObject json = readOptions(options, key);
    if (json.contains(QLatin1String("contentHeight")))
        widget->setInitialContentHeightAndMaximized(json.value(QLatin1String("contentHeight")).toInt(),
                                                    json.value(QLatin1String("contentMaximized")).toBool(true));
}

template <class Widget>
void storeContentHeight(Widget* widget, config::TSidebarOptions* options, const char* key)
{
    if (!options)
        return;
    QJsonObject json = readOptions(options, key);
    json.insert(QStringLiteral("contentHeight"), widget->maximizedContentHeight());
    json.insert(QStringLiteral("contentMaximized"), widget->isMaximized());
    options->setSection(QLatin1String(key), json);
}

/// The graphs' x in minutes, from -count steps to -1 step: one point per 4 s, or per
/// minute with session values.
QVariantList graphPoints(const double* values, const int count, const bool sessionValues)
{
    const float step = static_cast<float>(sessionValues ? 60 : 4) / 60.0f;
    QVariantList points;
    points.reserve(count);
    for (int i = 0; i < count; ++i)
        points.append(QVector2D((static_cast<float>(i) - static_cast<float>(count)) * step, static_cast<float>(values[i])));
    return points;
}

constexpr int TypeName = Qt::UserRole + 1;
constexpr int TypeImage = Qt::UserRole + 2;
constexpr int Value = Qt::UserRole + 3;
constexpr int ValueString = Qt::UserRole + 4;
constexpr int PercentageFromTotalString = Qt::UserRole + 5;
constexpr int TypeIdentifier = Qt::UserRole + 6;

}

// ----------------------------------------------------------------------------------------------
// TDamageTypedModel / TDamageSourceModel

TDamageTypedModel::TDamageTypedModel(const bool damageInputRoles, QObject* parent)
    : QAbstractListModel(parent)
    , m_damageInputRoles(damageInputRoles)
{}

int TDamageTypedModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : static_cast<int>(m_entries.size()); }

QVariant TDamageTypedModel::data(const QModelIndex& index, const int role) const
{
    if (!index.isValid() || index.row() >= static_cast<int>(m_entries.size()))
        return {};
    const Entry& entry = m_entries[static_cast<size_t>(index.row())];
    switch (role) {
        case TypeName: return format::damageTypeName(entry.element);
        case TypeImage: return format::damageTypeIcon(entry.element);
        case Value: return entry.value;
        case ValueString: return format::grouped(entry.value);
        case PercentageFromTotalString: return percentString(entry.fraction);
        case TypeIdentifier: return entry.element;
        default: return {};
    }
}

QHash<int, QByteArray> TDamageTypedModel::roleNames() const
{
    return {
        { TypeName, "typeName" },
        { TypeImage, "typeImage" },
        { Value, m_damageInputRoles ? "damageValue" : "value" },
        { ValueString, m_damageInputRoles ? "damageValueString" : "valueString" },
        { PercentageFromTotalString, "percentageFromTotalString" },
        { TypeIdentifier, "typeIdentifier" },
    };
}

void TDamageTypedModel::setEntries(std::vector<Entry> entries)
{
    beginResetModel();
    m_entries = std::move(entries);
    endResetModel();
}

int TDamageSourceModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : static_cast<int>(m_entries.size()); }

QVariant TDamageSourceModel::data(const QModelIndex& index, const int role) const
{
    if (!index.isValid() || index.row() >= static_cast<int>(m_entries.size()))
        return {};
    const Entry& entry = m_entries[static_cast<size_t>(index.row())];
    switch (role) {
        case Qt::UserRole + 1:
        case Qt::UserRole + 5: return entry.name;
        case Qt::UserRole + 2: return entry.value;
        case Qt::UserRole + 3: return format::grouped(entry.value);
        case Qt::UserRole + 4: return percentString(entry.fraction);
        default: return {};
    }
}

QHash<int, QByteArray> TDamageSourceModel::roleNames() const
{
    return {
        { Qt::UserRole + 1, "sourceName" },
        { Qt::UserRole + 2, "damageValue" },
        { Qt::UserRole + 3, "damageValueString" },
        { Qt::UserRole + 4, "percentageFromTotalString" },
        { Qt::UserRole + 5, "typeIdentifier" },
    };
}

void TDamageSourceModel::setEntries(std::vector<Entry> entries)
{
    beginResetModel();
    m_entries = std::move(entries);
    endResetModel();
}

// ----------------------------------------------------------------------------------------------
// TImpactWidgetController

namespace {

constexpr auto ImpactOptionsKey = "impactAnalyserWidgetOptions";

}

TImpactWidgetController::TImpactWidgetController(TImpactStorage* storage, QQuickItem* gameWindowItem, QQmlEngine* engine, QObject* parent)
    : TSidebarWidgetController(gameWindowItem, engine, parent)
    , m_storage(storage)
    , m_typedModel(new TDamageTypedModel(false, this))
{
    m_dpsGraphMaxY = 1.0;
    m_hpsGraphMaxY = 1.0;
    m_damageValuesTimer.setInterval(0);
    m_damageValuesTimer.setSingleShot(true);
    connect(&m_damageValuesTimer, &QTimer::timeout, this, &TImpactWidgetController::onDamageValuesChanged);
    connect(m_storage, &TImpactStorage::damageValuesChanged, &m_damageValuesTimer, qOverload<>(&QTimer::start));
    connect(m_storage, &TImpactStorage::healingValuesChanged, this, &TImpactWidgetController::healingValuesChanged);
    connect(m_storage, &TImpactStorage::sessionLengthChanged, this, &TImpactWidgetController::sessionLengthChanged);
    connect(m_storage, &TImpactStorage::optionsChanged, this, &TImpactWidgetController::optionsChanged);
    connect(m_storage, &TImpactStorage::graphValuesChanged, this, &TImpactWidgetController::onGraphValuesChanged);
    connect(m_storage, &TImpactStorage::allTimeValuesChanged, this, &TImpactWidgetController::allTimeValuesChanged);
    onDamageValuesChanged();
    Q_EMIT healingValuesChanged();
    Q_EMIT sessionLengthChanged();
    Q_EMIT optionsChanged();
    Q_EMIT allTimeValuesChanged();
    onGraphValuesChanged();
    widget()->createItem(QStringLiteral("ImpactWidget.qml"));
    if (QQuickItem* item = quickItem())
        connect(item, &QObject::destroyed, this, &TImpactWidgetController::onWidgetQuickItemDestroyed);
}

void TImpactWidgetController::setPremiumTimeStorage(game::TPremiumTimeStorage* premiumTimeStorage)
{
    if (m_premiumTimeStorage)
        disconnect(m_premiumTimeStorage, &game::TPremiumTimeStorage::premiumTimeChanged, this, &TImpactWidgetController::optionsChanged);
    m_premiumTimeStorage = premiumTimeStorage;
    if (m_premiumTimeStorage)
        connect(m_premiumTimeStorage, &game::TPremiumTimeStorage::premiumTimeChanged, this, &TImpactWidgetController::optionsChanged);
    Q_EMIT optionsChanged();
}

TImpactWidgetController::~TImpactWidgetController() { delete m_targetDialog; }

void TImpactWidgetController::setSidebarOptions(config::TSidebarOptions* options)
{
    m_options = options;
    onWidgetOptionsChanged();
}

QQuickItem* TImpactWidgetController::gameWindowQuickItem() const { return widget()->gameWindowItem(); }

void TImpactWidgetController::onCloseClicked() { onRequestClose(); }
void TImpactWidgetController::onRequestClose() { Q_EMIT widgetClosed(); }
void TImpactWidgetController::onRequestMoveToSidebar(const int TargetSidebar)
{
    widget()->requestMoveToSidebar(TargetSidebar);
    // qtclient: TSidebarWidget emits its own drag/move; also fire qtclient moc for SoftHook.
    if (TargetSidebar < 0)
        return;
    Q_EMIT widgetDragChanged(widget()->parentSidebarId(), false);
    Q_EMIT widgetWantsToMoveToSidebar(TargetSidebar, widget());
}
void TImpactWidgetController::onSetDragActive(const bool Active)
{
    widget()->setDragActive(Active);
    Q_EMIT widgetDragChanged(widget()->parentSidebarId(), Active);
}
void TImpactWidgetController::onSidebarDestroyed() { widget()->onSidebarDestroyed(); }
void TImpactWidgetController::onLevelUpClicked() {}
void TImpactWidgetController::setCursorToResizeVertical(const bool Enabled)
{
    widget()->setCursorToResizeVertical(Enabled);
}
void TImpactWidgetController::startContentSizeChangedTimer() { widget()->startContentSizeChangedTimer(); }
void TImpactWidgetController::onWidgetQuickItemDestroyed() {}

void TImpactWidgetController::saveWidgetOptions() { storeContentHeight(widget(), m_options, ImpactOptionsKey); }

/// CIP: the stored widget options are applied (saving is saveWidgetOptions).
void TImpactWidgetController::onWidgetOptionsChanged() { applyContentHeight(widget(), m_options, ImpactOptionsKey); }

void TImpactWidgetController::onDamageValuesChanged()
{
    const TImpactStorage::Summary& summary =
        m_storage->showSessionValues() ? m_storage->session(TImpactStorage::Damage) : m_storage->window(TImpactStorage::Damage);
    std::vector<TDamageTypedModel::Entry> entries;
    for (int e = 0; e < TImpactStorage::ElementCount; ++e) {
        const qint64 value = summary.byElement[static_cast<size_t>(e)];
        if (value != 0 && summary.total != 0)
            entries.push_back({ e, value, static_cast<double>(value) / static_cast<double>(summary.total) });
    }
    m_typedModel->setEntries(std::move(entries));
    Q_EMIT damageValuesChanged();
}

void TImpactWidgetController::onGraphValuesChanged()
{
    const bool session = m_storage->showSessionValues();
    const auto& damage = m_storage->graph(TImpactStorage::Damage);
    const auto& healing = m_storage->graph(TImpactStorage::Healing);
    m_dpsGraphData = graphPoints(damage.data(), static_cast<int>(damage.size()), session);
    m_hpsGraphData = graphPoints(healing.data(), static_cast<int>(healing.size()), session);
    m_dpsGraphMaxY = adjustGraphMaxY(m_dpsGraphMaxY, *std::max_element(damage.begin(), damage.end()));
    m_hpsGraphMaxY = adjustGraphMaxY(m_hpsGraphMaxY, *std::max_element(healing.begin(), healing.end()));
    Q_EMIT graphValuesChanged();
}

double TImpactWidgetController::perSecond(const TImpactStorage::Kind kind) const
{
    return m_storage->showSessionValues() ? m_storage->sessionPerSecond(kind) : m_storage->perSecond(kind);
}

QString TImpactWidgetController::damageSumString() const
{
    const TImpactStorage::Kind kind = TImpactStorage::Damage;
    return format::multi(m_storage->showSessionValues() ? m_storage->session(kind).total : m_storage->window(kind).total);
}

QString TImpactWidgetController::healingSumString() const
{
    const TImpactStorage::Kind kind = TImpactStorage::Healing;
    return format::multi(m_storage->showSessionValues() ? m_storage->session(kind).total : m_storage->window(kind).total);
}

QString TImpactWidgetController::maxDpsString() const { return rateString(m_storage->maxPerSecond(TImpactStorage::Damage)); }

QString TImpactWidgetController::maxHpsString() const { return rateString(m_storage->maxPerSecond(TImpactStorage::Healing)); }

double TImpactWidgetController::damagePerSecond() const { return perSecond(TImpactStorage::Damage); }

double TImpactWidgetController::healingPerSecond() const { return perSecond(TImpactStorage::Healing); }

QString TImpactWidgetController::dpsString() const { return rateString(damagePerSecond()); }

QString TImpactWidgetController::hpsString() const { return rateString(healingPerSecond()); }

bool TImpactWidgetController::isDpsGaugeVisible() const { return m_storage->gaugeVisible(TImpactStorage::Damage) && isPremiumPlayer(m_premiumTimeStorage); }

bool TImpactWidgetController::isHpsGaugeVisible() const { return m_storage->gaugeVisible(TImpactStorage::Healing) && isPremiumPlayer(m_premiumTimeStorage); }

double TImpactWidgetController::dpsTargetValue() const { return m_storage->gaugeTarget(TImpactStorage::Damage); }

double TImpactWidgetController::hpsTargetValue() const { return m_storage->gaugeTarget(TImpactStorage::Healing); }

QString TImpactWidgetController::dpsTargetValueString() const { return rateString(dpsTargetValue()); }

QString TImpactWidgetController::hpsTargetValueString() const { return rateString(hpsTargetValue()); }

bool TImpactWidgetController::isDpsGraphVisible() const { return m_storage->graphVisible(TImpactStorage::Damage) && isPremiumPlayer(m_premiumTimeStorage); }

bool TImpactWidgetController::isHpsGraphVisible() const { return m_storage->graphVisible(TImpactStorage::Healing) && isPremiumPlayer(m_premiumTimeStorage); }

double TImpactWidgetController::dpsGraphMaxY() const { return m_dpsGraphMaxY; }

QVariantList TImpactWidgetController::dpsGraphData() const { return m_dpsGraphData; }

double TImpactWidgetController::hpsGraphMaxY() const { return m_hpsGraphMaxY; }

QVariantList TImpactWidgetController::hpsGraphData() const { return m_hpsGraphData; }

QString TImpactWidgetController::damageAllTimeMaxString() const { return format::multi(m_storage->allTimeMax(TImpactStorage::Damage)); }

QString TImpactWidgetController::healingAllTimeMaxString() const { return format::multi(m_storage->allTimeMax(TImpactStorage::Healing)); }

bool TImpactWidgetController::isDamageTypesVisible() const { return m_storage->damageTypesVisible(); }

QObject* TImpactWidgetController::typedDamageModel() const { return m_typedModel; }

bool TImpactWidgetController::showSessionValues() const { return m_storage->showSessionValues(); }

/// CIP : resets, the period switch, both gauges, the type list, both graphs.
void TImpactWidgetController::onShowContextMenu()
{
    auto* menu = gamewindow::TContextMenuController::instance();
    if (!menu)
        return;
    menu->beginCustomMenu();
    connect(menu->addCustomEntry(qtTrId("impact_reset")), &gamewindow::TContextMenuEntryItem::triggered, this, [this] {
        m_dpsGraphMaxY = 1.0;
        m_hpsGraphMaxY = 1.0;
        m_storage->reset();
        Q_EMIT graphValuesChanged();
    });
    connect(menu->addCustomEntry(qtTrId("impact_reset_all_time")), &gamewindow::TContextMenuEntryItem::triggered, this, [this] {
        m_storage->resetAllTimeMax();
    });
    const bool premium = isPremiumPlayer(m_premiumTimeStorage);
    const bool session = m_storage->showSessionValues();
    connect(menu->addCustomEntry(qtTrId(session ? "impact_show_recent_values" : "impact_show_session_values")),
            &gamewindow::TContextMenuEntryItem::triggered, this, [this, session] { m_storage->setShowSessionValues(!session); });
    menu->addCustomSeparator();
    addGaugeEntries(TImpactStorage::Damage, premium);
    addGraphEntry(TImpactStorage::Damage, premium);
    menu->addCustomSeparator();
    gamewindow::TContextMenuEntryItem* types = menu->addCustomEntry(qtTrId("impact_show_damage_types"));
    types->setCheckable(true);
    types->setChecked(m_storage->damageTypesVisible());
    connect(types, &gamewindow::TContextMenuEntryItem::toggled, this, [this](const bool checked) { m_storage->setDamageTypesVisible(checked); });
    menu->addCustomSeparator();
    addGaugeEntries(TImpactStorage::Healing, premium);
    addGraphEntry(TImpactStorage::Healing, premium);
    menu->showCustomMenu();
}

/// The target entry (premium only) and the checkable gauge entry.
void TImpactWidgetController::addGaugeEntries(const TImpactStorage::Kind kind, const bool premium)
{
    auto* menu = gamewindow::TContextMenuController::instance();
    const bool damage = kind == TImpactStorage::Damage;
    if (premium) {
        connect(menu->addCustomEntry(qtTrId(damage ? "impact_set_dps_target" : "impact_set_hps_target")), &gamewindow::TContextMenuEntryItem::triggered,
                this, [this, kind] { showTargetDialog(kind); });
    }
    gamewindow::TContextMenuEntryItem* gauge =
        menu->addCustomEntry(qtTrId(damage ? "impact_show_dps_gauge" : "impact_show_hps_gauge"), premium ? QString() : qtTrId("context_premium_feature"));
    gauge->setCheckable(true);
    gauge->setChecked(m_storage->gaugeVisible(kind) && premium);
    connect(gauge, &gamewindow::TContextMenuEntryItem::toggled, this,
            [this, kind](const bool checked) { setVisibleIfPremium(&TImpactStorage::setGaugeVisible, kind, checked); });
}

/// The checkable graph entry.
void TImpactWidgetController::addGraphEntry(const TImpactStorage::Kind kind, const bool premium)
{
    auto* menu = gamewindow::TContextMenuController::instance();
    gamewindow::TContextMenuEntryItem* graph = menu->addCustomEntry(
        qtTrId(kind == TImpactStorage::Damage ? "impact_show_dps_graph" : "impact_show_hps_graph"), premium ? QString() : qtTrId("context_premium_feature"));
    graph->setCheckable(true);
    graph->setChecked(m_storage->graphVisible(kind) && premium);
    connect(graph, &gamewindow::TContextMenuEntryItem::toggled, this,
            [this, kind](const bool checked) { setVisibleIfPremium(&TImpactStorage::setGraphVisible, kind, checked); });
}

void TImpactWidgetController::setVisibleIfPremium(void (TImpactStorage::*set)(TImpactStorage::Kind, bool), const TImpactStorage::Kind kind,
                                                  const bool visible)
{
    if (isPremiumPlayer(m_premiumTimeStorage))
        (m_storage->*set)(kind, visible);
    else
        Q_EMIT publishGameAction(premiumStoreAction());
}

void TImpactWidgetController::onShowDpsGaugeContextMenu()
{
    auto* menu = gamewindow::TContextMenuController::instance();
    if (!menu)
        return;
    menu->beginCustomMenu();
    addGaugeEntries(TImpactStorage::Damage, isPremiumPlayer(m_premiumTimeStorage));
    menu->showCustomMenu();
}

void TImpactWidgetController::onShowHpsGaugeContextMenu()
{
    auto* menu = gamewindow::TContextMenuController::instance();
    if (!menu)
        return;
    menu->beginCustomMenu();
    addGaugeEntries(TImpactStorage::Healing, isPremiumPlayer(m_premiumTimeStorage));
    menu->showCustomMenu();
}

void TImpactWidgetController::onShowDpsGraphContextMenu()
{
    auto* menu = gamewindow::TContextMenuController::instance();
    if (!menu)
        return;
    menu->beginCustomMenu();
    addGraphEntry(TImpactStorage::Damage, isPremiumPlayer(m_premiumTimeStorage));
    menu->showCustomMenu();
}

void TImpactWidgetController::onShowHpsGraphContextMenu()
{
    auto* menu = gamewindow::TContextMenuController::instance();
    if (!menu)
        return;
    menu->beginCustomMenu();
    addGraphEntry(TImpactStorage::Healing, isPremiumPlayer(m_premiumTimeStorage));
    menu->showCustomMenu();
}

void TImpactWidgetController::setDesiredIsDpsGaugeVisible(const bool Visible)
{
    setVisibleIfPremium(&TImpactStorage::setGaugeVisible, TImpactStorage::Damage, Visible);
}

void TImpactWidgetController::setDesiredIsHpsGaugeVisible(const bool Visible)
{
    setVisibleIfPremium(&TImpactStorage::setGaugeVisible, TImpactStorage::Healing, Visible);
}

void TImpactWidgetController::setDesiredIsDpsGraphVisible(const bool Visible)
{
    setVisibleIfPremium(&TImpactStorage::setGraphVisible, TImpactStorage::Damage, Visible);
}

void TImpactWidgetController::setDesiredIsHpsGraphVisible(const bool Visible)
{
    setVisibleIfPremium(&TImpactStorage::setGraphVisible, TImpactStorage::Healing, Visible);
}

/// CIP / : a whole number, negative read as 0.
void TImpactWidgetController::onDpsTargetValueSelected(const QString& DpsTargetString)
{
    bool ok = false;
    const int value = DpsTargetString.toInt(&ok);
    if (ok)
        m_storage->setGaugeTarget(TImpactStorage::Damage, std::max(0, value));
}

void TImpactWidgetController::onHpsTargetValueSelected(const QString& HpsTargetString)
{
    bool ok = false;
    const int value = HpsTargetString.toInt(&ok);
    if (ok)
        m_storage->setGaugeTarget(TImpactStorage::Healing, std::max(0, value));
}

void TImpactWidgetController::showDpsTargetSelectionDialog() { showTargetDialog(TImpactStorage::Damage); }

void TImpactWidgetController::showHpsTargetSelectionDialog() { showTargetDialog(TImpactStorage::Healing); }

void TImpactWidgetController::showTargetDialog(const TImpactStorage::Kind kind)
{
    delete m_targetDialog;
    const bool damage = kind == TImpactStorage::Damage;
    m_targetDialog = new gamewindow::TGenericEnterTextDialogController();
    m_targetDialog->setCaption(qtTrId(damage ? "impact_dps_target_input_caption" : "impact_hps_target_input_caption"));
    m_targetDialog->setDescription(qtTrId(damage ? "impact_dps_target_input_description" : "impact_hps_target_input_description"));
    m_targetDialog->setMaxInputLength(9);
    m_targetDialog->setText(QString::number(static_cast<qint64>(m_storage->gaugeTarget(kind))));
    connect(m_targetDialog, &gamewindow::TGenericEnterTextDialogController::textEntered, this,
            damage ? &TImpactWidgetController::onDpsTargetValueSelected : &TImpactWidgetController::onHpsTargetValueSelected);
    m_targetDialog->dialog()->show();
}

// ----------------------------------------------------------------------------------------------
// TDamageInputWidgetController

namespace {

constexpr auto DamageInputOptionsKey = "damageInputAnalyserWidgetOptions";

QString sourceLabel(const QString& name) { return name.isEmpty() ? qtTrId("damageinput_other_damage_source") : name; }

}

TDamageInputWidgetController::TDamageInputWidgetController(QQuickItem* gameWindowItem, QQmlEngine* engine, QObject* parent)
    : TSidebarWidgetController(gameWindowItem, engine, parent)
    , m_sources(new TDamageSourceModel(this))
    , m_types(new TDamageTypedModel(true, this))
    , m_fromSource(new TDamageTypedModel(true, this))
{
    widget()->createItem(QStringLiteral("DamageInputWidget.qml"));
    if (QQuickItem* item = quickItem())
        connect(item, &QObject::destroyed, this, &TDamageInputWidgetController::onWidgetQuickItemDestroyed);
}

void TDamageInputWidgetController::connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession)
{
    m_gameSessionConnections.disconnectAll();
    m_gameSession = GameSession;
    const auto* session = dynamic_cast<const game::TGameSessionBase*>(m_gameSession.get());
    config::TCharacterConfigurationManager* configuration = session ? session->characterConfigurationManager().get() : nullptr;
    m_storage = configuration ? configuration->damageInputStorage() : nullptr;
    if (!m_storage)
        return;
    m_gameSessionConnections.add(
        connect(m_storage, &TDamageInputStorage::optionsChanged, this, &TDamageInputWidgetController::widgetConfigurationChanged));
    m_gameSessionConnections.add(connect(configuration, &config::TCharacterConfigurationManager::configurationLoadedForCharacter, this,
                                         &TDamageInputWidgetController::widgetConfigurationChanged));
    if (config::TSidebarOptions* options = configuration->sidebarOptions()) {
        m_options = options;
        m_gameSessionConnections.add(connect(options, &config::TSidebarOptions::damageInputAnalyserWidgetOptionsChanged, this,
                                             &TDamageInputWidgetController::onWidgetOptionsChanged));
    }
    m_gameSessionConnections.add(connect(m_storage, &TDamageInputStorage::valuesChanged, this, &TDamageInputWidgetController::updateLists));
    m_gameSessionConnections.add(connect(m_storage, &TDamageInputStorage::graphChanged, this, &TDamageInputWidgetController::updateGraph));
    onWidgetOptionsChanged();
    updateLists();
    updateGraph();
    Q_EMIT widgetConfigurationChanged();
}

QQuickItem* TDamageInputWidgetController::gameWindowQuickItem() const { return widget()->gameWindowItem(); }

void TDamageInputWidgetController::onCloseClicked() { onRequestClose(); }
void TDamageInputWidgetController::onRequestClose() { Q_EMIT widgetClosed(); }
void TDamageInputWidgetController::onRequestMoveToSidebar(const int TargetSidebar)
{
    widget()->requestMoveToSidebar(TargetSidebar);
    if (TargetSidebar < 0)
        return;
    Q_EMIT widgetDragChanged(widget()->parentSidebarId(), false);
    Q_EMIT widgetWantsToMoveToSidebar(TargetSidebar, widget());
}
void TDamageInputWidgetController::onSetDragActive(const bool Active)
{
    widget()->setDragActive(Active);
    Q_EMIT widgetDragChanged(widget()->parentSidebarId(), Active);
}
void TDamageInputWidgetController::onSidebarDestroyed() { widget()->onSidebarDestroyed(); }
void TDamageInputWidgetController::onLevelUpClicked() {}
void TDamageInputWidgetController::setCursorToResizeVertical(const bool Enabled)
{
    widget()->setCursorToResizeVertical(Enabled);
}
void TDamageInputWidgetController::startContentSizeChangedTimer() { widget()->startContentSizeChangedTimer(); }
void TDamageInputWidgetController::onWidgetQuickItemDestroyed() {}

void TDamageInputWidgetController::saveWidgetOptions() { storeContentHeight(widget(), m_options, DamageInputOptionsKey); }

/// CIP: the stored widget options are applied (saving is saveWidgetOptions).
/// The saved content height and maximized state of the widget.
void TDamageInputWidgetController::onWidgetOptionsChanged() { applyContentHeight(widget(), m_options, DamageInputOptionsKey); }

bool TDamageInputWidgetController::showDamageGraph() const { return m_storage && m_storage->showGraph(); }

bool TDamageInputWidgetController::showDamageTypeList() const { return m_storage && m_storage->showTypes(); }

bool TDamageInputWidgetController::showDamageSourceList() const { return m_storage && m_storage->showSources(); }

bool TDamageInputWidgetController::showSessionValues() const { return m_storage && m_storage->showSessionValues(); }

/// CIP.
QString TDamageInputWidgetController::totalDamageString() const { return format::grouped(m_storage ? m_storage->total() : 0); }

QString TDamageInputWidgetController::maxDpsTakenString() const { return format::grouped(m_storage ? m_storage->maxPerSecond() : 0); }

QObject* TDamageInputWidgetController::damageSourcesModel() const { return m_sources; }

QObject* TDamageInputWidgetController::damageTypesModel() const { return m_types; }

QObject* TDamageInputWidgetController::damageTypesFromSourceModel() const { return m_fromSource; }

QVariantList TDamageInputWidgetController::damageGraphModel() const { return m_graph; }

double TDamageInputWidgetController::damageTakenGraphMaxY() const { return m_graphMaxY; }

QString TDamageInputWidgetController::detailedDamageSource() const { return m_detailedSource; }

void TDamageInputWidgetController::updateLists()
{
    if (!m_storage)
        return;
    const double total = static_cast<double>(m_storage->total());
    std::vector<TDamageTypedModel::Entry> types;
    for (const auto& [element, value] : m_storage->elements()) {
        if (value != 0)
            types.push_back({ element, value, total > 0 ? static_cast<double>(value) / total : 0.0 });
    }
    m_types->setEntries(std::move(types));
    std::vector<TDamageSourceModel::Entry> sources;
    for (const TDamageInputStorage::Source& source : m_storage->sources())
        sources.push_back({ sourceLabel(source.name), source.total, total > 0 ? static_cast<double>(source.total) / total : 0.0 });
    m_sources->setEntries(std::move(sources));
    updateDetail();
    Q_EMIT damageTakenValuesChanged();
}

void TDamageInputWidgetController::updateDetail()
{
    if (!m_detailedSource.isEmpty() && m_storage) {
        for (const TDamageInputStorage::Source& source : m_storage->sources()) {
            if (sourceLabel(source.name) != m_detailedSource)
                continue;
            std::vector<TDamageTypedModel::Entry> entries;
            for (const auto& [element, value] : source.elements) {
                if (value != 0 && source.total != 0)
                    entries.push_back({ element, value, static_cast<double>(value) / static_cast<double>(source.total) });
            }
            m_fromSource->setEntries(std::move(entries));
            return;
        }
        m_detailedSource.clear();
    }
    Q_EMIT detailedDamageSourceChanged();
    m_fromSource->setEntries({});
}

void TDamageInputWidgetController::updateGraph()
{
    if (!m_storage)
        return;
    const std::vector<double> values = m_storage->graph(m_graphMaxY);
    m_graph = graphPoints(values.data(), static_cast<int>(values.size()), m_storage->showSessionValues());
    Q_EMIT damageTakenGraphChanged();
}

void TDamageInputWidgetController::onDamageSourceDetailsRequested(const QString& DamageSourceName)
{
    m_detailedSource = DamageSourceName == m_detailedSource ? QString() : DamageSourceName;
    Q_EMIT detailedDamageSourceChanged();
    updateDetail();
}

/// CIP .
void TDamageInputWidgetController::onShowContextMenu()
{
    auto* menu = gamewindow::TContextMenuController::instance();
    if (!menu || !m_storage)
        return;
    menu->beginCustomMenu();
    connect(menu->addCustomEntry(qtTrId("damageinput_reset")), &gamewindow::TContextMenuEntryItem::triggered, this, [this] { m_storage->reset(); });
    const bool session = m_storage->showSessionValues();
    connect(menu->addCustomEntry(qtTrId(session ? "damageinput_show_recent_values" : "damageinput_show_session_values")),
            &gamewindow::TContextMenuEntryItem::triggered, this, [this, session] { m_storage->setShowSessionValues(!session); });
    menu->addCustomSeparator();
    const auto checkable = [this, menu](const char* text, const bool checked, void (TDamageInputStorage::*set)(bool)) {
        gamewindow::TContextMenuEntryItem* entry = menu->addCustomEntry(qtTrId(text));
        entry->setCheckable(true);
        entry->setChecked(checked);
        connect(entry, &gamewindow::TContextMenuEntryItem::toggled, this, [this, set](const bool value) { (m_storage->*set)(value); });
    };
    checkable("damageinput_show_graph", m_storage->showGraph(), &TDamageInputStorage::setShowGraph);
    checkable("damageinput_show_types_list", m_storage->showTypes(), &TDamageInputStorage::setShowTypes);
    checkable("damageinput_show_sources_list", m_storage->showSources(), &TDamageInputStorage::setShowSources);
    menu->addCustomSeparator();
    connect(menu->addCustomEntry(qtTrId("copy_to_clipboard")), &gamewindow::TContextMenuEntryItem::triggered, this,
            [this] { Q_EMIT publishGameAction(copyToClipboardAction(exportText())); });
    menu->showCustomMenu();
}

/// CIP : the summary, the type list, the source list and the selected source's types.
QString TDamageInputWidgetController::exportText() const
{
    QStringList lines;
    lines.append(qtTrId("damageinput_summary_caption"));
    lines.append(QStringLiteral("%1 %2").arg(qtTrId("damageinput_total"), totalDamageString()));
    lines.append(QStringLiteral("%1 %2").arg(qtTrId("damageinput_maximum"), maxDpsTakenString()));
    const QString row = QStringLiteral("  %1 %2 (%3%)");
    lines.append(qtTrId("damageinput_damagetype_caption"));
    for (const TDamageTypedModel::Entry& entry : m_types->entries())
        lines.append(row.arg(format::damageTypeName(entry.element), format::grouped(entry.value), percentString(entry.fraction)));
    if (m_types->entries().empty())
        lines.append(qtTrId("damageinput_nodata"));
    lines.append(qtTrId("damageinput_damagesource_caption"));
    for (const TDamageSourceModel::Entry& entry : m_sources->entries())
        lines.append(row.arg(entry.name, format::grouped(entry.value), percentString(entry.fraction)));
    if (m_sources->entries().empty())
        lines.append(qtTrId("damageinput_nodata"));
    if (!m_fromSource->entries().empty()) {
        lines.append(m_detailedSource);
        for (const TDamageTypedModel::Entry& entry : m_fromSource->entries())
            lines.append(row.arg(format::damageTypeName(entry.element), format::grouped(entry.value), percentString(entry.fraction)));
    }
    return lines.join(QLatin1Char('\n'));
}

// ----------------------------------------------------------------------------------------------
// TPartyHuntMembersListModel / TPartyHuntWidgetController

int TPartyHuntMembersListModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : static_cast<int>(m_members.size()); }

QVariant TPartyHuntMembersListModel::data(const QModelIndex& index, const int role) const
{
    if (!index.isValid() || index.row() >= static_cast<int>(m_members.size()))
        return {};
    const TPartyHuntStorage::Member& member = m_members[static_cast<size_t>(index.row())];
    switch (role) {
        case CharacterId: return member.id;
        case Name: return member.name;
        case IsInParty: return member.active;
        case Gain: return static_cast<qulonglong>(member.loot);
        case Waste: return static_cast<qulonglong>(member.supplies);
        case Balance: return static_cast<qlonglong>(member.loot - member.supplies);
        case Damage: return static_cast<qulonglong>(member.damage);
        case Healing: return static_cast<qulonglong>(member.healing);
        case IsLeader: return member.id == m_leaderId;
        default: return {};
    }
}

QHash<int, QByteArray> TPartyHuntMembersListModel::roleNames() const
{
    QHash<int, QByteArray> roles = QAbstractListModel::roleNames();
    roles[CharacterId] = "characterID";
    roles[Name] = "name";
    roles[IsInParty] = "isInParty";
    roles[Gain] = "gain";
    roles[Waste] = "waste";
    roles[Balance] = "balance";
    roles[Damage] = "damage";
    roles[Healing] = "healing";
    roles[IsLeader] = "isLeader";
    return roles;
}

void TPartyHuntMembersListModel::setMembers(const std::vector<TPartyHuntStorage::Member>& members)
{
    beginResetModel();
    m_members = members;
    endResetModel();
}

void TPartyHuntMembersListModel::setLeaderId(const quint32 leaderId)
{
    if (m_leaderId == leaderId)
        return;
    m_leaderId = leaderId;
    if (rowCount() != 0)
        Q_EMIT dataChanged(index(0), index(rowCount() - 1), { IsLeader });
}

namespace {

constexpr auto PartyHuntOptionsKey = "partyHuntAnalyserOptions";
constexpr int SessionLengthIntervalMs = 7000;

}

TPartyHuntWidgetController::TPartyHuntWidgetController(TPartyHuntStorage* storage, QQuickItem* gameWindowItem, QQmlEngine* engine, QObject* parent)
    : TSidebarWidgetController(gameWindowItem, engine, parent)
    , m_storage(storage)
    , m_model(new TPartyHuntMembersListModel(this))
    , m_proxy(new gamewindow::TPartyHuntMembersListModelSortFilterProxy(this))
{
    m_proxy->setSourceModel(m_model);
    m_proxy->sort(0);
    m_partyMemberModel = QVariant::fromValue<QObject*>(m_proxy);
    m_sessionLengthTimer.setInterval(SessionLengthIntervalMs);
    connect(&m_sessionLengthTimer, &QTimer::timeout, this, &TPartyHuntWidgetController::sessionLengthChanged);
    connect(m_storage, &TPartyHuntStorage::partyHuntDataChanged, this, &TPartyHuntWidgetController::partyHuntDataChanged);
    connect(m_storage, &TPartyHuntStorage::sessionStartChanged, this, &TPartyHuntWidgetController::sessionLengthChanged);
    connect(m_storage, &TPartyHuntStorage::lootTypeChanged, this, &TPartyHuntWidgetController::lootTypeChanged);
    connect(m_storage, &TPartyHuntStorage::partyHuntDataChanged, this, &TPartyHuntWidgetController::onPartyHuntDataChanged);
    connect(m_storage, &TPartyHuntStorage::partyLeaderIDChanged, this, &TPartyHuntWidgetController::onPartyLeaderIDChanged);
    // qtclient: the widget outlives a character switch; the next session's own creature.
    connect(tibia::game::TGameNotify::instance(), &tibia::game::TGameNotify::gameStarted, this,
            &TPartyHuntWidgetController::tryConnectToPlayerPartyStateSignal);
    tryConnectToPlayerPartyStateSignal();
    onPartyHuntDataChanged();
    onPartyLeaderIDChanged();
    widget()->createItem(QStringLiteral("PartyHuntWidget.qml"));
    if (QQuickItem* item = quickItem())
        connect(item, &QObject::destroyed, this, &TPartyHuntWidgetController::onWidgetQuickItemDestroyed);
}

void TPartyHuntWidgetController::setSidebarOptions(config::TSidebarOptions* options)
{
    m_options = options;
    onWidgetOptionsChanged();
}

QQuickItem* TPartyHuntWidgetController::gameWindowQuickItem() const { return widget()->gameWindowItem(); }

void TPartyHuntWidgetController::onCloseClicked() { onRequestClose(); }
void TPartyHuntWidgetController::onRequestClose() { Q_EMIT widgetClosed(); }
void TPartyHuntWidgetController::onRequestMoveToSidebar(const int TargetSidebar)
{
    widget()->requestMoveToSidebar(TargetSidebar);
    if (TargetSidebar < 0)
        return;
    Q_EMIT widgetDragChanged(widget()->parentSidebarId(), false);
    Q_EMIT widgetWantsToMoveToSidebar(TargetSidebar, widget());
}
void TPartyHuntWidgetController::onSetDragActive(const bool Active)
{
    widget()->setDragActive(Active);
    Q_EMIT widgetDragChanged(widget()->parentSidebarId(), Active);
}
void TPartyHuntWidgetController::onSidebarDestroyed() { widget()->onSidebarDestroyed(); }
void TPartyHuntWidgetController::onLevelUpClicked() {}
void TPartyHuntWidgetController::setCursorToResizeVertical(const bool Enabled)
{
    widget()->setCursorToResizeVertical(Enabled);
}
void TPartyHuntWidgetController::startContentSizeChangedTimer() { widget()->startContentSizeChangedTimer(); }
void TPartyHuntWidgetController::onWidgetQuickItemDestroyed() {}

void TPartyHuntWidgetController::saveWidgetOptions() { storeContentHeight(widget(), m_options, PartyHuntOptionsKey); }

/// CIP: the stored content height and maximized state are applied to the widget.
void TPartyHuntWidgetController::onWidgetOptionsChanged() { applyContentHeight(widget(), m_options, PartyHuntOptionsKey); }

void TPartyHuntWidgetController::tryConnectToPlayerPartyStateSignal()
{
    // CIP: the own creature's party flag signal, once there is an own creature.
    creatures::TCreatureStorage* const storage = tibia::game::currentCreatureStorage();
    if (!storage)
        return;
    const std::shared_ptr<creatures::TCreature> player = storage->player();
    if (!player) {
        // qtclient: the widget can open before the own creature is known.
        connect(storage, &creatures::TCreatureStorage::playerAdded, this,
                &TPartyHuntWidgetController::tryConnectToPlayerPartyStateSignal, Qt::UniqueConnection);
        return;
    }
    if (m_partyStateCreature.data() == player.get())
        return;
    m_partyStateCreature = player.get();
    connect(player.get(), &creatures::TCreature::playerPartyFlagChanged, this, &TPartyHuntWidgetController::onPlayerPartyFlagChagned);
    onPlayerPartyFlagChagned();
}

bool TPartyHuntWidgetController::isPlayerInParty() const
{
    const creatures::TCreatureStorage* const storage = tibia::game::currentCreatureStorage();
    const std::shared_ptr<creatures::TCreature> player = storage ? storage->player() : nullptr;
    return player && player->isPartyMember();
}

quint32 TPartyHuntWidgetController::sessionEnd() const
{
    return isPlayerInParty() ? static_cast<quint32>(QDateTime::currentSecsSinceEpoch()) : m_partyStateChangedAt;
}

void TPartyHuntWidgetController::onPlayerPartyFlagChagned()
{
    if (isPlayerInParty())
        m_sessionLengthTimer.start();
    else
        m_sessionLengthTimer.stop();
    m_partyStateChangedAt = static_cast<quint32>(QDateTime::currentSecsSinceEpoch());
    Q_EMIT sessionLengthChanged();
}

void TPartyHuntWidgetController::onPartyHuntDataChanged() { m_model->setMembers(m_storage->members()); }

void TPartyHuntWidgetController::onPartyLeaderIDChanged() { m_model->setLeaderId(m_storage->leaderId()); }

QVariant TPartyHuntWidgetController::partyMemberModel() const { return m_partyMemberModel; }

QString TPartyHuntWidgetController::sessionLengthString() const
{
    const quint32 start = m_storage->sessionStart();
    const quint32 minutes = start == 0 ? 0 : (sessionEnd() - start) / 60;
    return QStringLiteral("%1:%2h").arg(minutes / 60, 2, 10, QLatin1Char('0')).arg(minutes % 60, 2, 10, QLatin1Char('0'));
}

/// CIP : price type 1 is the leader's prices.
QString TPartyHuntWidgetController::lootTypeString() const
{
    return qtTrId(m_storage->priceType() == 1 ? "partyhunt_loot_type_leader" : "partyhunt_loot_type_market");
}

qulonglong TPartyHuntWidgetController::totalGain() const
{
    qint64 sum = 0;
    for (const TPartyHuntStorage::Member& member : m_storage->members())
        sum += member.loot;
    return static_cast<qulonglong>(std::max<qint64>(0, sum));
}

qulonglong TPartyHuntWidgetController::totalWaste() const
{
    qint64 sum = 0;
    for (const TPartyHuntStorage::Member& member : m_storage->members())
        sum += member.supplies;
    return static_cast<qulonglong>(std::max<qint64>(0, sum));
}

qlonglong TPartyHuntWidgetController::totalBalance() const
{
    return static_cast<qlonglong>(totalGain()) - static_cast<qlonglong>(totalWaste());
}

/// The leader of the party resets the group's session and, with premium, picks the price
/// type; a member gets no reset entry; outside a party the local copy is cleared.
void TPartyHuntWidgetController::requestConfigurationContextMenu()
{
    auto* menu = gamewindow::TContextMenuController::instance();
    if (!menu)
        return;
    menu->beginCustomMenu();
    const game::TGameSessionBase* session = tibia::game::currentGameSession();
    const creatures::TCreatureStorage* creatureStorage =
        session && session->hasLocalPlayer() ? session->creatureStorage().get() : nullptr;
    const std::shared_ptr<creatures::TCreature> player = creatureStorage ? creatureStorage->player() : nullptr;
    const uint8_t shield = player ? player->shield() : 0;
    const bool inParty = static_cast<uint8_t>(shield - 3) < 8;
    const bool leader = m_storage->leaderId() == (creatureStorage ? creatureStorage->playerID() : 0);
    bool hasEntries = true;
    if (leader && inParty) {
        connect(menu->addCustomEntry(qtTrId("partyhunt_rest_for_group")), &gamewindow::TContextMenuEntryItem::triggered, this,
                [] {
                    if (const game::TGameSessionBase* s = tibia::game::currentGameSession();
                        s && s->cyclopediaProtocolMessageHandler())
                        s->cyclopediaProtocolMessageHandler()->sendResetPartyHuntAnalyser();
                });
        if (isPremiumPlayer(m_premiumTimeStorage))
            connect(menu->addCustomEntry(qtTrId(m_storage->priceType() == 0 ? "partyhunt_set_loot_type_leader" : "partyhunt_set_loot_type_market")),
                    &gamewindow::TContextMenuEntryItem::triggered, this,
                    [this] {
                        if (const game::TGameSessionBase* s = tibia::game::currentGameSession();
                            s && s->cyclopediaProtocolMessageHandler())
                            s->cyclopediaProtocolMessageHandler()->sendPartyHuntLootType(m_storage->priceType() == 0 ? 1 : 0);
                    });
    } else if (!inParty) {
        connect(menu->addCustomEntry(qtTrId("partyhunt_rest_local")), &gamewindow::TContextMenuEntryItem::triggered, this,
                [this] { m_storage->clear(); });
    } else {
        hasEntries = false;
    }
    if (hasEntries)
        menu->addCustomSeparator();
    connect(menu->addCustomEntry(qtTrId("copy_to_clipboard")), &gamewindow::TContextMenuEntryItem::triggered, this,
            [this] { Q_EMIT publishGameAction(copyToClipboardAction(exportText())); });
    menu->showCustomMenu();
}

/// CIP .
QString TPartyHuntWidgetController::exportText() const
{
    QStringList lines;
    const auto line = [&lines](const QString& label, const QString& value) { lines.append(QStringLiteral("%1: %2").arg(label, value)); };
    if (const quint32 start = m_storage->sessionStart(); start != 0)
        lines.append(qtTrId("huntinganalyser_session_time").arg(format::dateTime(start)).arg(format::dateTime(sessionEnd())));
    line(qtTrId("huntinganalyser_sessionlength"), sessionLengthString());
    line(qtTrId("partyhunt_loot_type_label"), lootTypeString());
    line(qtTrId("huntinganalyser_gain"), format::grouped(static_cast<qint64>(totalGain())));
    line(qtTrId("huntinganalyser_waste"), format::grouped(static_cast<qint64>(totalWaste())));
    line(qtTrId("huntinganalyser_gain_waste_sum"), format::grouped(totalBalance()));
    const auto memberLine = [&lines](const QString& label, const QString& value) { lines.append(QStringLiteral("\t%1: %2").arg(label, value)); };
    std::vector<TPartyHuntStorage::Member> members = m_storage->members();
    std::sort(members.begin(), members.end(), [](const TPartyHuntStorage::Member& a, const TPartyHuntStorage::Member& b) { return a.name < b.name; });
    for (const TPartyHuntStorage::Member& member : members) {
        lines.append(member.id == m_storage->leaderId() ? QStringLiteral("%1 (Leader)").arg(member.name) : member.name);
        memberLine(qtTrId("huntinganalyser_gain"), format::grouped(member.loot));
        memberLine(qtTrId("huntinganalyser_waste"), format::grouped(member.supplies));
        memberLine(qtTrId("huntinganalyser_gain_waste_sum"), format::grouped(member.loot - member.supplies));
        memberLine(qtTrId("damage"), format::grouped(member.damage));
        memberLine(qtTrId("healing"), format::grouped(member.healing));
    }
    return lines.join(QLatin1Char('\n'));
}

}
