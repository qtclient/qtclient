#pragma once

#include "qtclient/abi/gamewindow_api.h"

namespace tibia::mods {

/// The chrome table (gamewindow_abi.cpp) over the game window's objects (abi_internal.h).
const QtClientGameWindowApiV1* gameWindowAbiTable();
/// A new game window: the Mods' options pages go into its options dialog.
void bindGameWindowAbi();

} // namespace tibia::mods
