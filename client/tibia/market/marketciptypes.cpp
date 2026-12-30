#include "market/marketciptypes.h"

#include "protocol/marketassetinfo.h"
#include "protocol/protocolciptypes.h"

#include "container/containerciptypes.h"
#include <optional>

#include <protocol.pb.h>

namespace tibia::market {

namespace {

/// What the market browse message asks for.
enum class EMarketBrowse : uint32_t { OwnHistory = 1, OwnOffers = 2, ObjectOffers = 3 };

using namespace ::tibia::protobuf::protocol;


QString toQString(const std::string& text)
{
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

std::optional<uint8_t> tierOf(const AppearanceTypeUpgradeable& object)
{
    if (!object.has_tier())
        return std::nullopt;
    return static_cast<uint8_t>(object.tier());
}

/// CIP: the days of a statistics list and their totals.
TMarketStatistics statisticsFrom(const google::protobuf::RepeatedPtrField<MarketTransactionStatisticsForOneDay>& list)
{
    TMarketStatistics statistics;
    for (const MarketTransactionStatisticsForOneDay& source : list) {
        statistics.add(TMarketTradeStatisticsEntry{ source.transactions(), source.total_price(), source.lowest_price(),
                                                    source.highest_price() });
    }
    statistics.finish();
    return statistics;
}

std::vector<TMarketOffer> offersFrom(const google::protobuf::RepeatedPtrField<MarketOffer>& list, const EMarketOfferType type)
{
    std::vector<TMarketOffer> offers;
    for (const MarketOffer& source : list)
        offers.push_back(TMarketProtocolMessageHandler::offerFrom(source, type));
    return offers;
}

}


TMarketProtocolMessageHandler::TMarketProtocolMessageHandler(TMarketStorage* storage, QObject* parent)
    : cip::tibia::market::TMarketProtocolMessageHandler(parent)
    , m_storage(storage)
{
}

TMarketProtocolMessageHandler::~TMarketProtocolMessageHandler() = default;

void TMarketProtocolMessageHandler::sendBrowseItem(const uint16_t typeId, const std::optional<uint8_t> tier)
{
    if (typeId == 0)
        return;
    GameclientMessageMarketBrowse message;
    message.set_browse_type(static_cast<uint32_t>(EMarketBrowse::ObjectOffers));
    message.mutable_object()->set_object_id(typeId);
    if (tier)
        message.mutable_object()->set_tier(*tier);
    m_storage->setItemRequested(typeId, tier);
    Q_EMIT sendMarketBrowse(message);
}

void TMarketProtocolMessageHandler::sendBrowseOwnOffers()
{
    GameclientMessageMarketBrowse message;
    message.set_browse_type(static_cast<uint32_t>(EMarketBrowse::OwnOffers));
    m_storage->setOwnOffersRequested();
    Q_EMIT sendMarketBrowse(message);
}

void TMarketProtocolMessageHandler::sendBrowseHistory()
{
    GameclientMessageMarketBrowse message;
    message.set_browse_type(static_cast<uint32_t>(EMarketBrowse::OwnHistory));
    m_storage->setHistoryRequested();
    Q_EMIT sendMarketBrowse(message);
}

void TMarketProtocolMessageHandler::sendLeave()
{
    Q_EMIT sendMarketLeave(GameclientMessageMarketLeave());
}

void TMarketProtocolMessageHandler::sendCancel(const uint32_t timestamp, const uint16_t counter)
{
    GameclientMessageMarketCancel message;
    message.mutable_offer()->set_timestamp(timestamp);
    message.mutable_offer()->set_counter(counter);
    Q_EMIT sendMarketCancel(message);
}

void TMarketProtocolMessageHandler::sendAccept(const uint32_t timestamp, const uint16_t counter, const uint32_t amount)
{
    GameclientMessageMarketAccept message;
    message.mutable_offer()->set_timestamp(timestamp);
    message.mutable_offer()->set_counter(counter);
    message.set_amount(amount);
    Q_EMIT sendMarketAccept(message);
}

void TMarketProtocolMessageHandler::sendCreate(const EMarketOfferType type, const uint16_t typeId, const std::optional<uint8_t> tier,
                                               const uint32_t amount, const uint64_t piecePrice, const bool anonymous)
{
    GameclientMessageMarketCreate message;
    message.set_offer_type(type == EMarketOfferType::BUY ? 0 : 1);
    message.mutable_object()->set_object_id(typeId);
    if (tier)
        message.mutable_object()->set_tier(*tier);
    message.set_amount(amount);
    message.set_price(piecePrice);
    message.set_anonymous(anonymous);
    Q_EMIT sendMarketCreate(message);
}

void TMarketProtocolMessageHandler::handleMarketEnterMessage(const GameserverMessageMarketEnter& message)
{
    container::TObjectCountStorage::TCounts counts;
    for (const UpgradeableAppearanceTypeAndCount& entry : message.depot_objects()) {
        const auto tier = static_cast<uint8_t>(entry.object().tier());
        counts[{ static_cast<uint16_t>(entry.object().object_id()), tier }] = entry.count();
    }
    if (m_storage) {
        m_storage->setActiveOfferCount(static_cast<uint16_t>(message.active_offers()));
        m_storage->setCounts(counts);
    }
    Q_EMIT requestOpenMarketDialog();
}

void TMarketProtocolMessageHandler::handleMarketDetailMessage(const GameserverMessageMarketDetail& message)
{
    TMarketItemDetails details;
    details.typeId = static_cast<uint16_t>(message.object().object_id());
    details.tier = tierOf(message.object());
    size_t description = 0;
    for (const std::string* text : protocol::marketAssetInfo(message.descriptions())) {
        if (description < details.descriptions.size())
            details.descriptions[description++] = toQString(*text);
    }
    details.buy = statisticsFrom(message.buy_statistics());
    details.sell = statisticsFrom(message.sell_statistics());
    if (m_storage)
        m_storage->setItemDetails(details);
}

void TMarketProtocolMessageHandler::handleMarketLeaveMessage(const ::tibia::protobuf::protocol::GameserverMessageMarketLeave&)
{
    Q_EMIT requestCloseMarketDialog();
}

TMarketOffer TMarketProtocolMessageHandler::offerFrom(const MarketOffer& source, const EMarketOfferType type)
{
    TMarketOffer offer;
    offer.timestamp = source.id().timestamp();
    offer.counter = static_cast<uint16_t>(source.id().counter());
    offer.type = type;
    offer.typeId = static_cast<uint16_t>(source.object().object_id());
    offer.tier = tierOf(source.object());
    offer.amount = source.amount();
    offer.price = source.price();
    if (source.has_character_name())
        offer.bidder = toQString(source.character_name());
    // Only the cancelled, expired and accepted states are sent.
    if (source.has_state() && source.state() >= 1 && source.state() <= 3)
        offer.state = static_cast<EMarketOfferState>(source.state());
    return offer;
}

void TMarketProtocolMessageHandler::handleMarketBrowseMessage(const GameserverMessageMarketBrowse& message)
{
    TMarketOfferList offers;
    offers.buyOffers = offersFrom(message.buy_offers(), EMarketOfferType::BUY);
    offers.sellOffers = offersFrom(message.sell_offers(), EMarketOfferType::SELL);
    if (!m_storage)
        return;
    switch (message.request_type()) {
    case static_cast<uint32_t>(EMarketBrowse::OwnHistory):
        m_storage->setHistory(offers);
        break;
    case static_cast<uint32_t>(EMarketBrowse::OwnOffers):
        m_storage->setOwnOffers(offers);
        break;
    case static_cast<uint32_t>(EMarketBrowse::ObjectOffers):
        m_storage->setOffers(static_cast<uint16_t>(message.object().object_id()), tierOf(message.object()), offers);
        break;
    default:
        break;
    }
}

void TMarketProtocolMessageHandler::handleMessageMessage(const GameserverMessageMessage& message)
{
    // CIP's chat message mode 42: the market's.
    if (message.mode() == 42)
        Q_EMIT requestMarketMessageDialog(toQString(message.text()));
}

} // namespace tibia::market
