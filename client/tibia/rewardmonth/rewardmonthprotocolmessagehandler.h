#pragma once

#include <cip_gen.h>

#include <protocol.pb.h>

#include <QObject>

#include <memory>

namespace tibia {
namespace rewardmonth {

class TRewardMonthStorage;

/// The reward month dialog's message and claims (CIP:
/// rewardmonth::TRewardMonthProtocolMessageHandler).
class TRewardMonthProtocolMessageHandler final : public cip::tibia::rewardmonth::TRewardMonthProtocolMessageHandler
{
    Q_OBJECT
public:
    explicit TRewardMonthProtocolMessageHandler(std::shared_ptr<TRewardMonthStorage> storage, QObject* parent = nullptr);
    ~TRewardMonthProtocolMessageHandler() override;

    /// Fills the storage with the dialog's days, then opens the dialog. An
    /// unknown reward kind or claim type throws std::runtime_error.
    void handleRewardMonthDialogMessage(const ::tibia::protobuf::protocol::GameserverMessageRewardMonthDialog& message);

Q_SIGNALS:
    void sendRewardMonthClaim(const ::tibia::protobuf::protocol::GameclientMessageRewardMonthClaim& ClaimRewardMessage);

private:
    std::shared_ptr<TRewardMonthStorage> m_storage;
};

}
}
