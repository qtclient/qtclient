#include "cyclopedia/playeroffencestatsprovider.h"

#include "cyclopedia/statparts.h"

#include <protocol.pb.h>

#include <stdexcept>

namespace tibia::cyclopedia {

namespace {

template <class List>
std::map<int, double> sumByDamageType(const List& list)
{
    std::map<int, double> out;
    for (const auto& entry : list)
        out[static_cast<int>(entry.key())] += entry.value();
    return out;
}

template <class List>
game::IOffenceStatsProvider::SkillBonuses sumBySkill(const List& list)
{
    game::IOffenceStatsProvider::SkillBonuses out;
    for (const auto& entry : list) {
        auto& bonus = out[skillTypeFromProtocol(static_cast<int>(entry.skill_id()))];
        bonus.first += entry.first();
        bonus.second += entry.second();
    }
    return out;
}

}

int skillTypeFromProtocol(const int skill)
{
    switch (skill) {
        case 1: return 4;
        case 6: return 10;
        case 7: return 11;
        case 8: return 13;
        case 9: return 12;
        case 10: return 14;
        case 11: return 15;
        case 13: return 16;
        default: throw std::runtime_error("unhandled enum value");
    }
}

TPlayerOffenceStatsProvider::TPlayerOffenceStatsProvider(std::unique_ptr<protobuf::protocol::CharacterInfoOffenceStats> statistics)
    : m_statistics(std::move(statistics))
{}

TPlayerOffenceStatsProvider::~TPlayerOffenceStatsProvider() = default;

double TPlayerOffenceStatsProvider::critChance() const { return statPart(m_statistics->crit_chance(), 0); }

std::optional<double> TPlayerOffenceStatsProvider::critChance(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Base: return nonZeroPart(m_statistics->crit_chance(), 1);
        case ECombatStatSource::Equipment: return nonZeroPart(m_statistics->crit_chance(), 2);
        case ECombatStatSource::Imbuement: return nonZeroPart(m_statistics->crit_chance(), 3);
        case ECombatStatSource::SkillWheel: return nonZeroPart(m_statistics->crit_chance(), 4);
        case ECombatStatSource::Concoction: return nonZeroPart(m_statistics->crit_chance(), 5);
        case ECombatStatSource::EventBonus: return nonZeroPart(m_statistics->crit_chance(), 6);
        default: return std::nullopt;
    }
}

double TPlayerOffenceStatsProvider::critExtraDamage() const { return statPart(m_statistics->crit_damage(), 0); }

std::optional<double> TPlayerOffenceStatsProvider::critExtraDamage(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Base: return nonZeroPart(m_statistics->crit_damage(), 1);
        case ECombatStatSource::Equipment: return nonZeroPart(m_statistics->crit_damage(), 2);
        case ECombatStatSource::Imbuement: return nonZeroPart(m_statistics->crit_damage(), 3);
        case ECombatStatSource::SkillWheel: return nonZeroPart(m_statistics->crit_damage(), 4);
        case ECombatStatSource::Concoction: return nonZeroPart(m_statistics->crit_damage(), 5);
        default: return std::nullopt;
    }
}

double TPlayerOffenceStatsProvider::lifeLeech() const { return statPart(m_statistics->life_leech(), 0); }

std::optional<double> TPlayerOffenceStatsProvider::lifeLeech(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Equipment: return nonZeroPart(m_statistics->life_leech(), 1);
        case ECombatStatSource::Imbuement: return nonZeroPart(m_statistics->life_leech(), 2);
        case ECombatStatSource::SkillWheel: return nonZeroPart(m_statistics->life_leech(), 3);
        case ECombatStatSource::EventBonus: return nonZeroPart(m_statistics->life_leech(), 4);
        default: return std::nullopt;
    }
}

double TPlayerOffenceStatsProvider::manaLeech() const { return statPart(m_statistics->mana_leech(), 0); }

std::optional<double> TPlayerOffenceStatsProvider::manaLeech(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Equipment: return nonZeroPart(m_statistics->mana_leech(), 1);
        case ECombatStatSource::Imbuement: return nonZeroPart(m_statistics->mana_leech(), 2);
        case ECombatStatSource::SkillWheel: return nonZeroPart(m_statistics->mana_leech(), 3);
        case ECombatStatSource::EventBonus: return nonZeroPart(m_statistics->mana_leech(), 4);
        default: return std::nullopt;
    }
}

int TPlayerOffenceStatsProvider::flatDamageHealing() const { return static_cast<int>(statPart(m_statistics->flat_damage(), 0)); }

std::optional<int> TPlayerOffenceStatsProvider::flatDamageHealing(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Level: return nonZero(static_cast<int>(statPart(m_statistics->flat_damage(), 1)));
        case ECombatStatSource::SkillWheel: return nonZero(static_cast<int>(statPart(m_statistics->flat_damage(), 2)));
        default: return std::nullopt;
    }
}

int TPlayerOffenceStatsProvider::attackValue() const { return static_cast<int>(m_statistics->attack().weapon_attack()); }

std::optional<int> TPlayerOffenceStatsProvider::attackValue(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Base: return nonZero(static_cast<int>(m_statistics->attack().weapon_flat_modifier()));
        case ECombatStatSource::Equipment: return nonZero(static_cast<int>(m_statistics->attack().weapon_damage()));
        case ECombatStatSource::Skill: return nonZero(static_cast<int>(m_statistics->attack().weapon_skill_level()));
        case ECombatStatSource::CombatTactics: return nonZero(static_cast<int>(m_statistics->attack().weapon_skill_modifier()));
        default: return std::nullopt;
    }
}

int TPlayerOffenceStatsProvider::attackDamageType() const { return static_cast<int>(m_statistics->attack().weapon_element()); }

std::optional<int> TPlayerOffenceStatsProvider::attackSkill() const
{
    if (!attackValue(ECombatStatSource::Skill))
        return std::nullopt;
    return skillTypeFromProtocol(static_cast<int>(m_statistics->attack().weapon_skill_type()));
}

double TPlayerOffenceStatsProvider::convertedDamage() const { return m_statistics->conversion().value(); }

int TPlayerOffenceStatsProvider::convertedDamageType() const { return static_cast<int>(m_statistics->conversion().damage_type()); }

double TPlayerOffenceStatsProvider::cleave() const { return m_statistics->cleave().total(); }

int TPlayerOffenceStatsProvider::perfectShotDamage(const int range) const
{
    return range >= 1 ? static_cast<int>(statPart(m_statistics->perfect_shot(), range - 1)) : 0;
}

double TPlayerOffenceStatsProvider::alphaStrike() const { return m_statistics->damage_high_health(); }

double TPlayerOffenceStatsProvider::omegaStrike() const { return m_statistics->damage_low_health(); }

double TPlayerOffenceStatsProvider::armorPenetration() const { return m_statistics->armor_penetration(); }

std::map<int, double> TPlayerOffenceStatsProvider::elementalPierce() const { return sumByDamageType(m_statistics->elemental_pierce()); }

double TPlayerOffenceStatsProvider::onslaught() const { return statPart(m_statistics->onslaught(), 0); }

std::optional<double> TPlayerOffenceStatsProvider::onslaught(const ECombatStatSource source) const
{
    switch (source) {
        case ECombatStatSource::Equipment: return nonZeroPart(m_statistics->onslaught(), 1);
        case ECombatStatSource::Amplification: return nonZeroPart(m_statistics->onslaught(), 2);
        case ECombatStatSource::EventBonus: return nonZeroPart(m_statistics->onslaught(), 3);
        case ECombatStatSource::RewardMonth: return nonZeroPart(m_statistics->onslaught(), 4);
        default: return std::nullopt;
    }
}

std::vector<std::pair<int, double>> TPlayerOffenceStatsProvider::distanceAccuracy() const
{
    std::vector<std::pair<int, double>> out;
    for (const auto& entry : m_statistics->accuracy())
        out.emplace_back(static_cast<int>(entry.key()), entry.value());
    return out;
}

double TPlayerOffenceStatsProvider::damageAgainstPowerfulFoes() const { return m_statistics->powerful_foes(); }

std::map<std::string, double> TPlayerOffenceStatsProvider::specificTargetBonuses() const
{
    std::map<std::string, double> out;
    for (const auto& entry : m_statistics->specific_targets())
        out[entry.name()] += entry.value();
    return out;
}

std::map<int, double> TPlayerOffenceStatsProvider::elementSpellCritChances() const { return sumByDamageType(m_statistics->crit_chance_elements()); }

double TPlayerOffenceStatsProvider::offensiveRuneCritChance() const { return m_statistics->offensive_runes(); }

double TPlayerOffenceStatsProvider::autoAttackCritChance() const { return m_statistics->auto_attack(); }

std::map<int, double> TPlayerOffenceStatsProvider::elementSpellCritDamages() const { return sumByDamageType(m_statistics->crit_damage_elements()); }

double TPlayerOffenceStatsProvider::offensiveRuneCritDamage() const { return m_statistics->crit_damage_runes(); }

double TPlayerOffenceStatsProvider::autoAttackCritDamage() const { return m_statistics->crit_damage_auto_attack(); }

int TPlayerOffenceStatsProvider::lifeOnHit() const { return static_cast<int>(m_statistics->life_on_hit()); }

int TPlayerOffenceStatsProvider::manaOnHit() const { return static_cast<int>(m_statistics->mana_on_hit()); }

int TPlayerOffenceStatsProvider::lifeOnKill() const { return static_cast<int>(m_statistics->life_on_kill()); }

int TPlayerOffenceStatsProvider::manaOnKill() const { return static_cast<int>(m_statistics->mana_on_kill()); }

game::IOffenceStatsProvider::SkillBonuses TPlayerOffenceStatsProvider::autoAttackBonusFromSkills() const
{
    return sumBySkill(m_statistics->extra_damage_skills());
}

game::IOffenceStatsProvider::SkillBonuses TPlayerOffenceStatsProvider::spellBonusDamageFromSkills() const
{
    return sumBySkill(m_statistics->extra_damage_spells());
}

game::IOffenceStatsProvider::SkillBonuses TPlayerOffenceStatsProvider::spellBonusHealingFromSkills() const
{
    return sumBySkill(m_statistics->extra_healing_spells());
}

}
