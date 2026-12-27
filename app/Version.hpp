#pragma once

// REQ-233
// The release version the game shows, in the menu's corner and in the City
// window: MECHAPUNK_VERSION of the root CMakeLists.

namespace mechapunk {

inline constexpr const char* kVersionText = "Mechapunk " MECHAPUNK_RELEASE_VERSION;

}  // namespace mechapunk
