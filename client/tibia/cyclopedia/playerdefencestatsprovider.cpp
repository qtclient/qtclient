#include "cyclopedia/playerdefencestatsprovider.h"

#include "cyclopedia/statparts.h"

#include <protocol.pb.h>

#include "cyclopedia/playeroffencestatsprovider.h"

#include <algorithm>

namespace tibia::cyclopedia {

namespace {

/// The resistance kind of an element's total.
constexpr uint32_t TotalResistance = 4;

/// The source of a resistance part by its kind.
ECombatStatSource resistanceSource(const uint32_t kind)
{
    switch (kind) {
        case 0: return ECombatStatSource::Equipment;
        case 1: return ECombatStatSource::Imbuement;
        case 2: return ECombatStatSource::SkillWheel;
        default: return ECombatStatSource::Concoction;
    }
}

}

TPlayerDefenceStatsProvider::TPlayerDefenceStatsProvider(std::unique_ptr<protobuf::protocol::CharacterInfoDefenceStats> statistics)
    : m_statistics(std::move(statistics))
{}

TPlayerDefenceStatsProvider::~TPlayerDefenceStatsProvider() = default;

int TPlayerDefenceStatsProvider::armor() const
{
    return static_cast<int>(m_statistics->armor().armor());
}

int TPlayerDefenceStatsProvider::mantra() const
{
    return static_cast<int>(m_statistics->mantra().mantra());
}

int TPlayerDefenceStatsProvider::defence() const
{
    return static_cast<int>(m_statistics->defence().defence());
}

std::optional<int> TPlayerDefenceStatsProvider::defence(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Equipment: return nonZero(static_cast<int>(m_statistics->defence().equipment()));
        case ECombatStatSource::Skill: return nonZero(static_cast<int>(m_statistics->defence().shielding()));
        case ECombatStatSource::SkillWheel: return nonZero(static_cast<int>(m_statistics->defence().wheel()));
        default: return std::nullopt;
    }
}

std::optional<int> TPlayerDefenceStatsProvider::defenceSkill() const
{
    if (!defence(ECombatStatSource::Skill))
        return std::nullopt;
    return skillTypeFromProtocol(static_cast<int>(m_statistics->defence().skill_type()));
}

double TPlayerDefenceStatsProvider::mitigation() const
{
    return statPart(m_statistics->mitigation(), 0);
}

std::optional<double> TPlayerDefenceStatsProvider::mitigation(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Equipment: return nonZeroPart(m_statistics->mitigation(), 1);
        case ECombatStatSource::Defence: return nonZeroPart(m_statistics->mitigation(), 2);
        case ECombatStatSource::Skill: return nonZeroPart(m_statistics->mitigation(), 3);
        case ECombatStatSource::SkillWheel: return nonZeroPart(m_statistics->mitigation(), 4);
        default: return std::nullopt;
    }
}

std::optional<int> TPlayerDefenceStatsProvider::mitigationSkill() const
{
    // The skill part of the mitigation is always shielding's.
    constexpr int ShieldingSkill = 10;
    if (!mitigation(ECombatStatSource::Skill))
        return std::nullopt;
    return ShieldingSkill;
}

std::vector<game::IDefenceStatsProvider::ElementalResistance> TPlayerDefenceStatsProvider::elementalResistances() const
{
    // Physical .. death are always listed; the totals of the message fill
    // them, other damage types are added after them.
    std::vector<ElementalResistance> result;
    for (int damageType = 0; damageType < 7; ++damageType)
        result.push_back({ damageType, std::nullopt, 0.0 });
    for (const auto& resistance : m_statistics->resistances()) {
        if (resistance.kind() != TotalResistance)
            continue;
        const auto damageType = static_cast<int>(resistance.element());
        const auto it = std::ranges::find_if(result, [damageType](const ElementalResistance& r) { return r.damageType == damageType; });
        if (it != result.end())
            it->value = resistance.value();
        else
            result.push_back({ damageType, std::nullopt, resistance.value() });
    }
    return result;
}

std::vector<game::IDefenceStatsProvider::ElementalResistance>
TPlayerDefenceStatsProvider::elementalResistanceSources(const int damageType) const
{
    std::vector<ElementalResistance> result;
    for (const auto& resistance : m_statistics->resistances()) {
        if (resistance.kind() == TotalResistance || static_cast<int>(resistance.element()) != damageType)
            continue;
        result.push_back({ damageType, resistanceSource(resistance.kind()), resistance.value() });
    }
    return result;
}

uint32_t TPlayerDefenceStatsProvider::magicShieldCapacity() const
{
    return m_statistics->magic_shield().total();
}

uint32_t TPlayerDefenceStatsProvider::magicShieldCapacityFlat() const
{
    return m_statistics->magic_shield().flat();
}

double TPlayerDefenceStatsProvider::magicShieldCapacityPercent() const
{
    return m_statistics->magic_shield().percent();
}

int TPlayerDefenceStatsProvider::damageReflection() const
{
    return static_cast<int>(m_statistics->reflection().physical());
}

double TPlayerDefenceStatsProvider::dodge() const
{
    return statPart(m_statistics->dodge(), 0);
}

std::optional<double> TPlayerDefenceStatsProvider::dodge(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Equipment: return nonZeroPart(m_statistics->dodge(), 1);
        case ECombatStatSource::Amplification: return nonZeroPart(m_statistics->dodge(), 2);
        case ECombatStatSource::EventBonus: return nonZeroPart(m_statistics->dodge(), 3);
        case ECombatStatSource::SkillWheel: return nonZeroPart(m_statistics->dodge(), 4);
        case ECombatStatSource::RewardMonth: return nonZeroPart(m_statistics->dodge(), 5);
        default: return std::nullopt;
    }
}

}
