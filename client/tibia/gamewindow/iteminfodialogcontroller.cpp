#include "iteminfodialogcontroller.h"
#include "appearances/appearancecategory.h"
#include "cyclopedia/cyclopediaciptypes.h"
#include "game/gamesessionbase.h"
#include "gamewindow/appearancetypefilterselection.h"

#include "game/gameciptypes.h"

#include "analysers/analyserstorages.h"
#include "analysers/itempricestorage.h"
#include "config/characterconfigurationmanager.h"
#include "config/clientoptions.h"
#include "creatures/creaturestorage.h"
#include "cyclopedia/itemtrackingstorage.h"
#include "quickloot/quicklootblackwhiteliststorage.h"
#include "gamewindow/marketcontroller.h"
#include "input/gameaction.h"

#include <tibia/appearances/appearancetype.h>
#include <tibia/assets/things.h>

#include <QDateTime>
#include <QLocale>
#include <QStringList>

#include <algorithm>
#include <array>
#include <tuple>
#include <tibia/appearances/appearanceinstance.h>

namespace tibia::gamewindow {

namespace {

using A = input::EGameAction;
using Proxy = TAppearanceTypeListModelSortFilterProxy;

/// The market's category order (CIP), copied from TMarketController.
constexpr std::array<int, 27> CategoryOrder{ 1, 2, 3, 4, 24, 5, 6, 7, 8, 9, 10, 25, 11, 12, 13, 26, 23, 14, 15, 16, 17, 18, 19, 27, 20, 21, 29 };
constexpr int TibiaCoinsCategory = 0x17;
constexpr int UnsortedCategory = 0x1c;
constexpr int GoldCategory = 0x1e;
/// CIP : at most one inspect request per 500 ms, 100 ms at the soonest.
constexpr qint64 InspectInterval = 500;
constexpr qint64 InspectMinimumDelay = 100;
/// The inspection list window of an answer to the Cyclopedia.
constexpr int CyclopediaInspection = 1;

QString englishNumber(const qint64 value) { return QLocale(QLocale::English).toString(value); }

TAppearanceTypePtr itemType(const appearances::TAppearancesManager* appearancesManager, const uint16_t typeId)
{
    if (typeId == 0 || !appearancesManager)
        return nullptr;
    return appearancesManager->findAppearanceType(appearances::EAppearanceCategory::Object, typeId);
}

/// CIP : the market category; the coins are "Gold", the rest "Unsorted".
int itemCategory(const TAppearanceTypePtr& type)
{
    switch (type->getId()) {
        case 3031:
        case 3035:
        case 3043: return GoldCategory;
        default: break;
    }
    return type->isMarketable() ? type->marketProperties()->category : UnsortedCategory;
}

/// The NPCs of one name and currency (CIP).
struct NpcOffer
{
    QString name;
    QStringList locations;
    uint32_t buyPrice = 0;
    uint32_t salePrice = 0;
    uint32_t currencyTypeId = 0;
    std::string currencyFlag;
};

std::vector<NpcOffer> npcOffers(const TAppearanceTypePtr& type)
{
    std::vector<NpcOffer> offers;
    for (const auto& npc : type->npcTradeData()) {
        offers.push_back({ npc.name, npc.locations, npc.buyPrice, npc.salePrice, npc.currencyObjectId(),
                           npc.currencyQuestFlagName().toStdString() });
    }
    return offers;
}

QString currencyString(const appearances::TAppearancesManager* appearancesManager, const NpcOffer& offer)
{
    if (offer.currencyTypeId != 0) {
        const TAppearanceTypePtr currency = itemType(appearancesManager, static_cast<uint16_t>(offer.currencyTypeId));
        return qtTrId("iteminfo_npcdata_other_currency").arg(currency ? QString::fromStdString(currency->getName()) : QString());
    }
    if (!offer.currencyFlag.empty())
        return qtTrId("iteminfo_npcdata_other_currency").arg(QString::fromStdString(offer.currencyFlag));
    return qtTrId("iteminfo_npcdata_common_currency");
}

QString npcLine(const appearances::TAppearancesManager* appearancesManager, const NpcOffer& offer, const uint32_t price)
{
    const QString location = offer.locations.size() == 1 ? offer.locations.front() : qtTrId("iteminfo_npc_multiple_locations");
    return qtTrId("iteminfo_npcdata").arg(englishNumber(price), currencyString(appearancesManager, offer), offer.name, location);
}

}

TItemInspectData::TItemInspectData(const TInspectObjectData& Data, QObject* parent)
    : cip::tibia::gamewindow::TInspectObjectQMLData(parent)
{
    // CIP : one table row per description, the first without top padding.
    static const QString Row = QStringLiteral("<tr>  <td width=\"150\" style=\"text-align:right; padding-right:%3px; padding-top:%4px\">%1:</td>"
                                              "  <td style=\"padding-top:%4px\">%2</td></tr>");
    m_appearanceID = Data.appearance ? Data.appearance->id() : 0;
    m_objectCount = 1;
    m_objectInformation = QStringLiteral("<table width=\"100%\">");
    m_clipboardReadyText = qtTrId("inspect_inspecting").arg(Data.name) + QLatin1Char('\n');
    bool first = true;
    for (const auto& [key, text] : Data.details) {
        m_objectInformation += Row.arg(key, text).arg(5).arg(first ? 0 : 5);
        m_clipboardReadyText += QStringLiteral("%1: %2\n").arg(key, text);
        first = false;
    }
    m_objectInformation += QStringLiteral("</table>");
}

TItemInfoDialogController::TItemInfoDialogController(std::shared_ptr<appearances::TAppearancesManager> AppearancesManager,
                                                     config::TClientOptions* ClientOptions, QObject* parent)
    : cip::tibia::gamewindow::TItemInfoDialogController(parent)
    , m_pAppearancesManager(std::move(AppearancesManager))
    , m_pClientOptions(ClientOptions)
    , m_proxy(false, true, false, ClientOptions)
{
    m_appearanceTypeListModel = QVariant::fromValue<QObject*>(&m_proxy);
    buildCategories();
    m_indexOfSelectedClassification = -1;
    m_availableClassifications = { QString() };
    m_inspectTimer.setSingleShot(true);
    m_lastInspect = QDateTime::currentMSecsSinceEpoch();
    connect(&m_inspectTimer, &QTimer::timeout, this, &TItemInfoDialogController::onInspectRequestTimeoutReached);

    rebuildEntries();
    resetInspect();
}

TItemInfoDialogController::~TItemInfoDialogController()
{
    m_typeId = 0;
    Q_EMIT itemSelectedChanged();
    resetInspect();
}

void TItemInfoDialogController::buildCategories()
{
    for (const int identifier : categoryIdentifiers())
        m_categories << new TQmlObjectCategory(identifier, this);
}

std::vector<int> TItemInfoDialogController::categoryIdentifiers()
{
    std::vector<int> identifiers(CategoryOrder.begin(), CategoryOrder.end());
    for (const int extra : { GoldCategory, UnsortedCategory }) {
        const QString name = TQmlObjectCategory::translate(extra);
        const auto it = std::ranges::find_if(identifiers, [&name](const int identifier) {
            return TQmlObjectCategory::translate(identifier).compare(name, Qt::CaseInsensitive) >= 0;
        });
        identifiers.insert(it, extra);
    }
    std::erase(identifiers, TibiaCoinsCategory);
    return identifiers;
}

TAppearanceTypeEntry TItemInfoDialogController::cyclopediaEntry(const TAppearanceTypePtr& type)
{
    TAppearanceTypeEntry entry;
    entry.typeId = type->getId();
    entry.name = QString::fromStdString(type->getName());
    entry.marketCategory = itemCategory(type);
    entry.classification = type->getClassification();
    if (type->isMarketable()) {
        entry.requiredLevel = static_cast<int>(type->getMinimumLevel());
        entry.professions = type->restrictVocationMask();
    }
    entry.hasClothSlot = type->isCloth();
    entry.clothSlot = type->getClothSlot();
    for (const auto& npc : type->npcTradeData()) {
        if (npc.buyPrice != 0)
            entry.imbuements << npc.name;
    }
    return entry;
}

void TItemInfoDialogController::rebuildEntries()
{
    std::vector<TAppearanceTypeEntry> entries;
    if (m_pAppearancesManager) {
        for (const TAppearanceTypePtr& type : m_pAppearancesManager->getCyclopediaObjectTypes())
            entries.push_back(cyclopediaEntry(type));
    }
    m_proxy.resetTypes(entries);
}

bool TItemInfoDialogController::categorySupportsTiers(const int category) const
{
    return categoryHasClassifiedTypes(m_proxy, category);
}

TAppearanceTypeFilter TItemInfoDialogController::currentFilter() const
{
    const TAppearanceTypeFilterSelection classification = classificationFilterSelection(
        m_enableTierAndClassificationSelection, m_pGameSession.get(), m_indexOfSelectedClassification);
    // The four buttons are set by the proxy's setCategoryFilter / setNameFilter overloads; no tier drop-down here.
    return appearanceTypeFilter(false, false, false, false, classification, {});
}

void TItemInfoDialogController::updateAvailableClassifications()
{
    m_availableClassifications = classificationFilterEntries(m_enableTierAndClassificationSelection, m_pGameSession.get());
    Q_EMIT availableClassificationsChanged();
}

void TItemInfoDialogController::setEnableTier(const bool enable)
{
    m_enableTierAndClassificationSelection = enable;
    Q_EMIT enableTierAndClassificationSelectionChanged();
    updateAvailableClassifications();
}

void TItemInfoDialogController::setClassificationIndex(const int index)
{
    m_indexOfSelectedClassification = index;
    Q_EMIT indexOfSelectedClassificationChanged();
}

void TItemInfoDialogController::connectToGameSession(const std::shared_ptr<game::IGameSession>& GameSession)
{
    hideDialogTab();
    m_pGameSession = std::dynamic_pointer_cast<game::TGameSessionBase>(GameSession);
    if (m_pGameSession) {
        rebuildEntries();
        m_proxy.connectToStorages(m_pGameSession->playerData(), m_pGameSession->itemPriceStorage().get(), m_pGameSession->itemTrackingStorage(),
                                  nullptr, nullptr);
    }
    setEnableTier(false);
}

void TItemInfoDialogController::showDialogTab()
{
    hideDialogTab();
    if (m_pGameSession) {
        const config::TCharacterConfigurationManager* configuration = m_pGameSession->characterConfigurationManager().get();
        m_connections.add(connect(m_pGameSession->gameProtocolMessageHandler().get(),
                                  &game::TGameProtocolMessageHandler::inspectObjectDataReceived, this,
                                  &TItemInfoDialogController::onInspectObjectDataReceived));
        m_connections.add(connect(configuration, &config::TCharacterConfigurationManager::configurationChangedFromUserInput, this,
                                  &TItemInfoDialogController::onCharacterConfigurationChanged));
        m_connections.add(connect(configuration->itemPriceStorage(), &analysers::TItemPriceStorage::marketPricesAvailable, this,
                                  &TItemInfoDialogController::lootValueChanged));
        onCharacterConfigurationChanged();
        m_proxy.connectToStorages(m_pGameSession->playerData(), m_pGameSession->itemPriceStorage().get(), m_pGameSession->itemTrackingStorage(),
                                  nullptr, nullptr);
    }
    if (m_premiumTimeStorage) {
        m_connections.add(connect(m_premiumTimeStorage.data(), &game::TPremiumTimeStorage::premiumTimeChanged, this,
                                  &TItemInfoDialogController::premiumTimeChanged));
        Q_EMIT premiumTimeChanged();
    }
    setEnableTier(false);
    setClassificationIndex(-1);
}

void TItemInfoDialogController::hideDialogTab()
{
    Q_EMIT disconnectFromControllerRequest();
    m_connections.disconnectAll();
    m_proxy.resetFilters();
    m_proxy.disconnectFromStorages();
    m_typeId = 0;
    Q_EMIT itemSelectedChanged();
    resetInspect();
}

void TItemInfoDialogController::requestCategorySelect(const int CategoryIdentifier, const bool FilterByLevel, const bool FilterByVocation,
                                                      const bool OnlyOneHanWeapons, const bool OnlyTwoHandWeapons)
{
    if (categorySupportsTiers(CategoryIdentifier)) {
        m_enableTierAndClassificationSelection = true;
        Q_EMIT enableTierAndClassificationSelectionChanged();
        if (CategoryIdentifier != m_category)
            setClassificationIndex(0);
        updateAvailableClassifications();
    } else {
        setEnableTier(false);
        setClassificationIndex(-1);
    }
    m_category = CategoryIdentifier;
    m_proxy.setCategoryFilter(CategoryIdentifier, FilterByLevel, FilterByVocation, OnlyOneHanWeapons, OnlyTwoHandWeapons, currentFilter(), false);
}

void TItemInfoDialogController::requestNameSelect(const QString& NameFilter, const bool FilterByLevel, const bool FilterByVocation,
                                                  const bool OnlyOneHanWeapons, const bool OnlyTwoHandWeapons)
{
    m_category = -1;
    if (m_indexOfSelectedClassification < 0) {
        setEnableTier(true);
        setClassificationIndex(0);
    }
    m_proxy.setNameFilter(NameFilter, FilterByLevel, FilterByVocation, OnlyOneHanWeapons, OnlyTwoHandWeapons, currentFilter(), false);
}

void TItemInfoDialogController::onClassificationFilterWasSelected(const int SelectedIndex, const QString& NameFilter, const bool FilterByLevel,
                                                                  const bool FilterByVocation, const bool OnlyOneHandWeapons,
                                                                  const bool OnlyTwoHandWeapons, const bool ShowLockerOnly)
{
    setClassificationIndex(SelectedIndex);
    if (NameFilter.isEmpty())
        m_proxy.setCategoryFilter(m_category, FilterByLevel, FilterByVocation, OnlyOneHandWeapons, OnlyTwoHandWeapons, currentFilter(),
                                  ShowLockerOnly);
    else
        m_proxy.setNameFilter(NameFilter, FilterByLevel, FilterByVocation, OnlyOneHandWeapons, OnlyTwoHandWeapons, currentFilter(),
                              ShowLockerOnly);
}

void TItemInfoDialogController::resetInspect()
{
    TInspectObjectData loading;
    loading.details = { { qtTrId("status"), qtTrId("iteminfo_loading_second_column") } };
    setInspectData(new TItemInspectData(loading, this));
    m_npcBuyData.clear();
    m_npcSellData.clear();
    Q_EMIT npcDataChanged();
    setSelectedTypeId(0);
    m_inspectTimer.stop();
}

void TItemInfoDialogController::setSelectedTypeId(const uint16_t typeId)
{
    if (typeId == m_typeId)
        return;
    m_typeId = typeId;
    Q_EMIT lootValueChanged();
    Q_EMIT trackingChanged();
    Q_EMIT itemSelectedChanged();
    Q_EMIT lootBlackWhitelistChanged();
}

analysers::TItemPriceStorage* TItemInfoDialogController::prices() const
{
    return m_pGameSession ? m_pGameSession->characterConfigurationManager()->itemPriceStorage() : nullptr;
}

cyclopedia::TItemTrackingStorage* TItemInfoDialogController::itemTracking() const
{
    return m_pGameSession ? m_pGameSession->characterConfigurationManager()->itemTrackingStorage() : nullptr;
}

quickloot::TQuickLootBlackWhitelistStorage* TItemInfoDialogController::lootBlackWhitelist() const
{
    return m_pGameSession ? m_pGameSession->characterConfigurationManager()->quickLootBlackWhitelistStorage() : nullptr;
}

void TItemInfoDialogController::setPrimaryLootValueSource(const int source)
{
    if (source == m_primaryLootValueSource)
        return;
    m_primaryLootValueSource = source;
    Q_EMIT primaryLootValueSourceChanged();
}

void TItemInfoDialogController::onCharacterConfigurationChanged()
{
    if (!m_pGameSession || !m_pGameSession->characterConfigurationManager()->isConfigurationLoaded())
        return;
    setPrimaryLootValueSource(prices()->primaryLootValueSource(m_typeId));
    Q_EMIT lootValueChanged();
    Q_EMIT trackingChanged();
    Q_EMIT lootBlackWhitelistChanged();
}

void TItemInfoDialogController::onInspectObjectDataReceived(const std::vector<TInspectObjectData>& InspectObjectList,
                                                            const game::EInspectionListWindow ClientWindow)
{
    if (ClientWindow != CyclopediaInspection)
        return;
    setInspectData(InspectObjectList.empty() ? nullptr : new TItemInspectData(InspectObjectList.front(), this));
}

void TItemInfoDialogController::setInspectData(TItemInspectData* data)
{
    QObject* previous = m_inspectData;
    m_inspectData = data;
    Q_EMIT inspectDataChanged();
    if (previous)
        previous->deleteLater();
}

void TItemInfoDialogController::requestItemSelect(const int AppearanceId)
{
    resetInspect();
    setSelectedTypeId(static_cast<uint16_t>(AppearanceId));
    if (m_pGameSession) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        m_inspectTimer.start(static_cast<int>(std::max(InspectMinimumDelay, m_lastInspect + InspectInterval - now)));
        setPrimaryLootValueSource(prices()->primaryLootValueSource(m_typeId));
    }
    if (itemType(m_pAppearancesManager.get(), m_typeId))
        updateNpcData();
}

void TItemInfoDialogController::onInspectRequestTimeoutReached()
{
    if (!m_pGameSession || m_typeId == 0)
        return;
    m_lastInspect = QDateTime::currentMSecsSinceEpoch();
    m_pGameSession->cyclopediaProtocolMessageHandler()->sendInspectCyclopediaObject(m_typeId);
}

void TItemInfoDialogController::updateNpcData()
{
    m_npcBuyData.clear();
    m_npcSellData.clear();
    if (const TAppearanceTypePtr type = itemType(m_pAppearancesManager.get(), m_typeId)) {
        std::vector<NpcOffer> offers = npcOffers(type);
        const auto key = [](const NpcOffer& offer) { return std::tie(offer.buyPrice, offer.locations, offer.name); };
        std::ranges::sort(offers, [](const NpcOffer& a, const NpcOffer& b) {
            return std::tie(b.buyPrice, a.locations, a.name) < std::tie(a.buyPrice, b.locations, b.name);
        });
        for (const NpcOffer& offer : offers) {
            if (offer.buyPrice != 0)
                m_npcBuyData << npcLine(m_pAppearancesManager.get(), offer, offer.buyPrice);
        }
        // CIP re-sorts the sellers by the price they pay, not the one they ask.
        std::ranges::sort(offers, [&key](const NpcOffer& a, const NpcOffer& b) { return key(a) < key(b); });
        for (const NpcOffer& offer : offers) {
            if (offer.salePrice != 0)
                m_npcSellData << npcLine(m_pAppearancesManager.get(), offer, offer.salePrice);
        }
    }
    Q_EMIT npcDataChanged();
}

bool TItemInfoDialogController::hasWeaponProficiency() const
{
    const TAppearanceTypePtr type = itemType(m_pAppearancesManager.get(), m_typeId);
    return type && type->getProficiencyId() != 0;
}

void TItemInfoDialogController::setPremiumTimeStorage(game::TPremiumTimeStorage* storage) { m_premiumTimeStorage = storage; }

bool TItemInfoDialogController::isPremium() const { return m_premiumTimeStorage && m_premiumTimeStorage->isPremium(); }

int TItemInfoDialogController::primaryLootValueSource() const { return m_primaryLootValueSource; }

QString TItemInfoDialogController::userDefinedValueString() const
{
    return m_typeId && prices() ? QString::number(prices()->customSalePrice(m_typeId)) : QStringLiteral("0");
}

QString TItemInfoDialogController::marketValueString() const
{
    return m_typeId && prices() ? englishNumber(static_cast<qint64>(prices()->marketPrice(m_typeId))) : QStringLiteral("0");
}

QString TItemInfoDialogController::lootValueString() const
{
    return m_typeId && prices() ? englishNumber(static_cast<qint64>(prices()->lootPrice(m_typeId))) : QStringLiteral("0");
}

QString TItemInfoDialogController::lootValueBackgroundUrlSource() const
{
    if (m_typeId == 0 || !prices() || m_pClientOptions->colorizeLootStyle() == 0)
        return {};
    const int level = prices()->lootValueLevel(m_typeId);
    if (level == 0)
        return {};
    return QStringLiteral("image://%1/%2").arg(QStringLiteral("containerslot-glowingborders")).arg(level - 1);
}

bool TItemInfoDialogController::isTracked() const { return itemTracking() && itemTracking()->isTracked(m_typeId); }

bool TItemInfoDialogController::canTrackAdditionalItems() const { return itemTracking() && !itemTracking()->isTrackedItemListFull(); }

bool TItemInfoDialogController::isLootBlackWhitelisted() const
{
    return lootBlackWhitelist() && lootBlackWhitelist()->isListed(m_typeId);
}

bool TItemInfoDialogController::canBlackWhitelistAdditionalItems() const { return lootBlackWhitelist() && !lootBlackWhitelist()->isListFull(); }

int TItemInfoDialogController::blackWhiteListType() const { return lootBlackWhitelist() ? lootBlackWhitelist()->listType() : 0; }

void TItemInfoDialogController::requestPrimaryLootValueSelect(const int PrimaryLootValueSource)
{
    if (!m_pGameSession || !m_pGameSession->characterConfigurationManager()->isConfigurationLoaded())
        return;
    if (prices()->setPrimaryLootValueSource(m_typeId, PrimaryLootValueSource))
        sendChangedLootPrice();
    Q_EMIT lootValueChanged();
}

void TItemInfoDialogController::sendChangedLootPrice()
{
    if (!m_pGameSession)
        return;
    const std::shared_ptr<creatures::TCreature> player = m_pGameSession->playerCreature().lock();
    const std::shared_ptr<analysers::TPartyHuntStorage>& partyHunt = m_pGameSession->partyHuntStorage();
    if (player && player->isPartyMember() && player->creatureId() == partyHunt->leaderId() && partyHunt->priceType() == 1)
        m_pGameSession->cyclopediaProtocolMessageHandler()->sendPartyHuntObjectPrices({ m_typeId });
}

void TItemInfoDialogController::requestCustomSaleValue(const QString& CustomSaleValueText)
{
    // Not a number: 0.
    const auto price = static_cast<quint32>(CustomSaleValueText.toInt());
    if (!prices() || prices()->customSalePrice(m_typeId) == price)
        return;
    if (prices()->setCustomSalePrice(m_typeId, price))
        sendChangedLootPrice();
    Q_EMIT lootValueChanged();
}

void TItemInfoDialogController::requestOpenStoreWithPremiumTime()
{
    auto action = std::make_shared<input::TGameActionOpenStore>(store::TStoreOpenParameters{.openAction = store::OPEN_PREMIUM_OR_BOOSTS, .premiumDetail = 0});
    Q_EMIT publishGameAction(action);
}

void TItemInfoDialogController::requestItemTracking(const bool TrackItem)
{
    if (!itemTracking())
        return;
    if (TrackItem)
        itemTracking()->trackItem(m_typeId, false, true);
    else
        itemTracking()->untrackItem(m_typeId);
    Q_EMIT trackingChanged();
}

void TItemInfoDialogController::requestItemBlackWhitelisting(const bool BlackWhitelistItem)
{
    // The configuration's change tells QML.
    if (lootBlackWhitelist()) {
        if (BlackWhitelistItem)
            lootBlackWhitelist()->addItem(m_typeId);
        else
            lootBlackWhitelist()->removeItem(m_typeId);
    }
}

void TItemInfoDialogController::onWeaponProficiencyDialogButtonClicked()
{
    if (m_typeId == 0)
        return;
    auto action = std::make_shared<input::gameactions::TGameActionOpenWeaponProficiencyDialog>(static_cast<uint16_t>(m_typeId));
    Q_EMIT publishGameAction(action);
}

void TItemInfoDialogController::showType(const uint16_t typeId)
{
    m_proxy.setTypeFilter(typeId);
    requestItemSelect(typeId);
    Q_EMIT itemListSelectionRequest(0);
}

TCyclopediaDialogContext TItemInfoDialogController::captureContext() const
{
    TItemInfoCyclopediaContext context;
    context.category = m_proxy.category();
    context.name = m_proxy.name();
    context.buttons[0] = m_proxy.filterByLevel();
    context.buttons[1] = m_proxy.filterByVocation();
    context.buttons[2] = m_proxy.onlyOneHandWeapons();
    context.buttons[3] = m_proxy.onlyTwoHandWeapons();
    context.typeId = m_typeId;
    return context;
}

void TItemInfoDialogController::restoreContext(const TCyclopediaDialogContext& CyclopediaContext)
{
    const auto& context = cyclopediaContextAs<TItemInfoCyclopediaContext>(CyclopediaContext);
    Q_EMIT filterOptionsUpdateRequest(context.buttons[0], context.buttons[1], context.buttons[2], context.buttons[3]);
    if (context.category == -1) {
        if (context.name.isEmpty()) {
            if (context.typeId != 0)
                showType(context.typeId);
        } else {
            Q_EMIT setNameFilterRequest(context.name);
        }
    } else {
        for (int index = 0; index < m_categories.size(); ++index) {
            const auto* category = qobject_cast<cip::tibia::gamewindow::TQmlObjectCategory*>(m_categories[index]);
            if (category && category->categoryIdentifier() == context.category) {
                Q_EMIT categoryListSelectionRequest(index);
                break;
            }
        }
    }
    if (context.typeId == 0)
        return;
    m_proxy.applyFilterNow();
    for (int row = 0; row < m_proxy.rowCount(); ++row) {
        if (displayTypeIdAt(m_proxy, row) == context.typeId) {
            Q_EMIT itemListSelectionRequest(row);
            return;
        }
    }
}

}
