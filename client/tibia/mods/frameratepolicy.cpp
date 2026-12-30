#include "mods/frameratepolicy.h"

#include <algorithm>
#include <cstring>

namespace tibia::mods {
namespace {

constexpr int HighestLimit = 1000;
constexpr int LongestIdleTimeMs = 1000;

FrameRatePolicy g_policy;

}

void setFrameRatePolicy(const QtClientFrameRatePolicyV1* policy)
{
    FrameRatePolicy next;
    if (policy) {
        QtClientFrameRatePolicyV1 given{};
        std::memcpy(&given, policy, std::min(policy->struct_size ? policy->struct_size : sizeof(given), sizeof(given)));
        next.canDisableLimit = given.can_disable_limit != 0;
        next.connectLimitSlider = given.connect_limit_slider != 0;
        next.maxLimit = std::clamp(given.max_limit, next.maxLimit, HighestLimit);
        next.maxLimiterLimit = std::max(next.maxLimiterLimit, next.maxLimit);
        if (given.set_update_idle_time && given.update_idle_time_ms >= 0)
            next.updateIdleTimeMs = std::min(given.update_idle_time_ms, LongestIdleTimeMs);
    }
    g_policy = next;
}

const FrameRatePolicy& frameRatePolicy()
{
    return g_policy;
}

}
