#include "mods/frameratepolicy.h"

#include <gtest/gtest.h>

#include <cstddef>

using tibia::mods::frameRatePolicy;
using tibia::mods::setFrameRatePolicy;

namespace {

void expectDefaults()
{
    EXPECT_FALSE(frameRatePolicy().canDisableLimit);
    EXPECT_FALSE(frameRatePolicy().connectLimitSlider);
    EXPECT_EQ(frameRatePolicy().maxLimit, 200);
    EXPECT_EQ(frameRatePolicy().maxLimiterLimit, 255);
    EXPECT_EQ(frameRatePolicy().updateIdleTimeMs, 4);
}

}

TEST(FrameRatePolicy, DefaultsWithoutAPolicy)
{
    setFrameRatePolicy(nullptr);
    expectDefaults();
    QtClientFrameRatePolicyV1 empty{};
    empty.struct_size = sizeof(empty);
    setFrameRatePolicy(&empty);
    expectDefaults();
}

TEST(FrameRatePolicy, TakesAModsValues)
{
    QtClientFrameRatePolicyV1 policy{};
    policy.struct_size = sizeof(policy);
    policy.can_disable_limit = 1;
    policy.connect_limit_slider = 1;
    policy.max_limit = 500;
    policy.set_update_idle_time = 1;
    policy.update_idle_time_ms = 0;
    setFrameRatePolicy(&policy);
    EXPECT_TRUE(frameRatePolicy().canDisableLimit);
    EXPECT_TRUE(frameRatePolicy().connectLimitSlider);
    EXPECT_EQ(frameRatePolicy().maxLimit, 500);
    EXPECT_EQ(frameRatePolicy().maxLimiterLimit, 500);
    EXPECT_EQ(frameRatePolicy().updateIdleTimeMs, 0);
    setFrameRatePolicy(nullptr);
    expectDefaults();
}

TEST(FrameRatePolicy, BoundsTheValuesAndReadsOnlyTheGivenSize)
{
    QtClientFrameRatePolicyV1 policy{};
    policy.struct_size = sizeof(policy);
    policy.max_limit = 100000;
    policy.set_update_idle_time = 1;
    policy.update_idle_time_ms = -1;
    setFrameRatePolicy(&policy);
    EXPECT_EQ(frameRatePolicy().maxLimit, 1000);
    EXPECT_EQ(frameRatePolicy().updateIdleTimeMs, 4);

    policy.struct_size = offsetof(QtClientFrameRatePolicyV1, max_limit);
    setFrameRatePolicy(&policy);
    expectDefaults();
    setFrameRatePolicy(nullptr);
}
