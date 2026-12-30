#pragma once

// qtclient: a Mod's changes to the frame rate limit. No CipSoft counterpart; without
// a policy every value is the one of a bare build.

#include "qtclient/abi/registry.h"

namespace tibia::mods {

struct FrameRatePolicy
{
    /// The graphics options let the player turn the limit off.
    bool canDisableLimit = false;
    /// The graphics options' slider shows and stores the limit.
    bool connectLimitSlider = false;
    /// The highest limit the client options keep when they load.
    int maxLimit = 200;
    /// The highest limit the limiter takes.
    int maxLimiterLimit = 255;
    /// Milliseconds Qt waits before a window update request without V-Sync.
    int updateIdleTimeMs = 4;
};

/// Mod API `set_frame_rate_policy`. Null restores the defaults.
void setFrameRatePolicy(const QtClientFrameRatePolicyV1* policy);
const FrameRatePolicy& frameRatePolicy();

}
