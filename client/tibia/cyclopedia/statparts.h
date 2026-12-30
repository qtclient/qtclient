#pragma once

#include "protocol/statsvalues.h"

#include <cstddef>
#include <optional>

namespace tibia::cyclopedia {

/// A character info stat is a row of its total and the parts of it by source;
/// a part it does not have counts as zero.
template <class Stats>
auto statPart(const Stats& stats, const int index)
{
    const auto values = protocol::statsValues(stats);
    return static_cast<std::size_t>(index) < values.size() ? values[static_cast<std::size_t>(index)]
                                                           : typename decltype(values)::value_type{};
}

/// CIP: a source part is reported only when it is not zero.
template <class Value>
std::optional<Value> nonZero(const Value value)
{
    return value != Value{} ? std::optional<Value>(value) : std::nullopt;
}

template <class Stats>
std::optional<double> nonZeroPart(const Stats& stats, const int index)
{
    return nonZero(static_cast<double>(statPart(stats, index)));
}

}
