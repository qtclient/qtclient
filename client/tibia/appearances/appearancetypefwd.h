#pragma once

#include <vector>

namespace tibia::appearances {
class TAppearanceType;
}

using TAppearanceType = tibia::appearances::TAppearanceType;
using TAppearanceTypePtr = TAppearanceType*;
using TAppearanceTypeList = std::vector<TAppearanceTypePtr>;
