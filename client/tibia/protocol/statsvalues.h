#pragma once

// The stats messages of the character info that are plain rows of values (value1, value2, …).

#include <array>
#include <cstdint>
#include <type_traits>

namespace tibia::protocol {

/// The values of a stats message in field order.
template<typename Stats>
auto statsValues(const Stats& stats)
{
    if constexpr (requires { stats.value7(); })
        return std::array { stats.value1(), stats.value2(), stats.value3(), stats.value4(), stats.value5(), stats.value6(), stats.value7() };
    else if constexpr (requires { stats.value6(); })
        return std::array { stats.value1(), stats.value2(), stats.value3(), stats.value4(), stats.value5(), stats.value6() };
    else if constexpr (requires { stats.value5(); })
        return std::array { stats.value1(), stats.value2(), stats.value3(), stats.value4(), stats.value5() };
    else if constexpr (requires { stats.value4(); })
        return std::array { stats.value1(), stats.value2(), stats.value3(), stats.value4() };
    else
        return std::array { stats.value1(), stats.value2(), stats.value3() };
}

/// Sets the values of a stats message in field order; `read` fills one value and may fail.
template<typename Stats, typename Read>
bool setStatsValues(Stats& stats, Read&& read)
{
    auto values = statsValues(stats);
    for (auto& value : values) {
        if (!read(value))
            return false;
    }
    stats.set_value1(values[0]);
    stats.set_value2(values[1]);
    stats.set_value3(values[2]);
    if constexpr (requires { stats.value4(); })
        stats.set_value4(values[3]);
    if constexpr (requires { stats.value5(); })
        stats.set_value5(values[4]);
    if constexpr (requires { stats.value6(); })
        stats.set_value6(values[5]);
    if constexpr (requires { stats.value7(); })
        stats.set_value7(values[6]);
    return true;
}

}
