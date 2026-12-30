#include "cyclopedia/playermiscstatsprovider.h"

#include "cyclopedia/statparts.h"

#include <protocol.pb.h>

#include <algorithm>

namespace tibia::cyclopedia {

namespace {

template <class List>
std::vector<game::IMiscStatsProvider::TimedEffect> timedEffects(const List& list)
{
    std::vector<game::IMiscStatsProvider::TimedEffect> out;
    out.reserve(static_cast<size_t>(list.size()));
    for (const auto& entry : list)
        out.push_back({ static_cast<uint16_t>(entry.id()), static_cast<int64_t>(entry.duration()) });
    return out;
}

template <class List>
std::vector<game::IMiscStatsProvider::SpellAugment> spellAugments(const List& list)
{
    std::vector<game::IMiscStatsProvider::SpellAugment> out;
    out.reserve(static_cast<size_t>(list.size()));
    for (const auto& entry : list)
        out.push_back({ static_cast<uint8_t>(entry.type()), static_cast<uint16_t>(entry.spell_id()), entry.value() });
    return out;
}

}

TPlayerMiscStatsProvider::TPlayerMiscStatsProvider(std::unique_ptr<protobuf::protocol::CharacterInfoMiscStats> statistics)
    : m_statistics(std::move(statistics))
{}

TPlayerMiscStatsProvider::~TPlayerMiscStatsProvider() = default;

int TPlayerMiscStatsProvider::currentBlessings() const { return static_cast<int>(m_statistics->blessings().blessings()); }

int TPlayerMiscStatsProvider::maxBlessings() const { return static_cast<int>(m_statistics->blessings().total()); }

std::vector<game::IMiscStatsProvider::TimedEffect> TPlayerMiscStatsProvider::activeConcoctions() const
{
    return timedEffects(m_statistics->concoctions());
}

std::vector<game::IMiscStatsProvider::TimedEffect> TPlayerMiscStatsProvider::consumableCooldowns() const
{
    return timedEffects(m_statistics->foods());
}

double TPlayerMiscStatsProvider::momentum() const { return statPart(m_statistics->momentum(), 0); }

std::optional<double> TPlayerMiscStatsProvider::momentum(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Equipment: return nonZeroPart(m_statistics->momentum(), 1);
        case ECombatStatSource::Amplification: return nonZeroPart(m_statistics->momentum(), 2);
        case ECombatStatSource::SkillWheel: return nonZeroPart(m_statistics->momentum(), 3);
        case ECombatStatSource::EventBonus: return nonZeroPart(m_statistics->momentum(), 4);
        case ECombatStatSource::RewardMonth: return nonZeroPart(m_statistics->momentum(), 5);
        default: return std::nullopt;
    }
}

double TPlayerMiscStatsProvider::transcendence() const { return statPart(m_statistics->transcendence(), 0); }

std::optional<double> TPlayerMiscStatsProvider::transcendence(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Amplification: return nonZeroPart(m_statistics->transcendence(), 1);
        case ECombatStatSource::Equipment: return nonZeroPart(m_statistics->transcendence(), 2);
        case ECombatStatSource::EventBonus: return nonZeroPart(m_statistics->transcendence(), 3);
        case ECombatStatSource::RewardMonth: return nonZeroPart(m_statistics->transcendence(), 4);
        default: return std::nullopt;
    }
}

double TPlayerMiscStatsProvider::amplification() const { return statPart(m_statistics->amplification(), 0); }

std::optional<double> TPlayerMiscStatsProvider::amplification(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Equipment: return nonZeroPart(m_statistics->amplification(), 1);
        case ECombatStatSource::EventBonus: return nonZeroPart(m_statistics->amplification(), 2);
        case ECombatStatSource::RewardMonth: return nonZeroPart(m_statistics->amplification(), 3);
        default: return std::nullopt;
    }
}

std::vector<game::IMiscStatsProvider::SpellAugment> TPlayerMiscStatsProvider::proficiencySpellAugments() const
{
    // Sorted by spell then type; equal neighbours add up.
    std::vector<SpellAugment> sorted = spellAugments(m_statistics->proficiency_augments());
    std::sort(sorted.begin(), sorted.end(), [](const SpellAugment& a, const SpellAugment& b) {
        const auto spellA = static_cast<unsigned>(a.spellId);
        const auto spellB = static_cast<unsigned>(b.spellId);
        return spellA != spellB ? spellA < spellB : a.type < b.type;
    });
    std::vector<SpellAugment> out;
    for (const SpellAugment& augment : sorted) {
        if (!out.empty() && out.back().spellId == augment.spellId && out.back().type == augment.type)
            out.back().value += augment.value;
        else
            out.push_back(augment);
    }
    return out;
}

std::vector<game::IMiscStatsProvider::SpellAugment> TPlayerMiscStatsProvider::skillWheelSpellAugments() const
{
    return spellAugments(m_statistics->wheel_augments());
}

std::vector<game::IMiscStatsProvider::SpellAugment> TPlayerMiscStatsProvider::equipmentSpellAugments() const
{
    return spellAugments(m_statistics->equipped_augments());
}

}
