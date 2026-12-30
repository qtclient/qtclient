#pragma once

#include "game/defencestatsprovider.h"

#include <memory>

namespace tibia::protobuf::protocol {
class CharacterInfoDefenceStats;
}

namespace tibia {
namespace cyclopedia {

/// The defence stats of the character info message (CIP:
/// cyclopedia::TPlayerDefenceStatsProvider, made by TCharacterInfoStorage). Keeps the message.
class TPlayerDefenceStatsProvider final : public game::IDefenceStatsProvider
{
public:
    explicit TPlayerDefenceStatsProvider(std::unique_ptr<protobuf::protocol::CharacterInfoDefenceStats> statistics);
    ~TPlayerDefenceStatsProvider() override;

    int armor() const override;
    int mantra() const override;
    int defence() const override;
    std::optional<int> defence(ECombatStatSource source) const override;
    std::optional<int> defenceSkill() const override;
    double mitigation() const override;
    std::optional<double> mitigation(ECombatStatSource source) const override;
    std::optional<int> mitigationSkill() const override;
    std::vector<ElementalResistance> elementalResistances() const override;
    std::vector<ElementalResistance> elementalResistanceSources(int damageType) const override;
    uint32_t magicShieldCapacity() const override;
    uint32_t magicShieldCapacityFlat() const override;
    double magicShieldCapacityPercent() const override;
    int damageReflection() const override;
    double dodge() const override;
    std::optional<double> dodge(ECombatStatSource source) const override;

private:
    std::unique_ptr<protobuf::protocol::CharacterInfoDefenceStats> m_statistics;
};

}
}
