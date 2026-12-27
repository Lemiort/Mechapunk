#pragma once

// REQ-260
// The viewer's window: the building lab, grown to show any object of the game.

#include <chrono>

#include "ViewerOptions.hpp"

struct GLFWwindow;

namespace mechapunk {

inline constexpr int kViewerWidth = 1600;
inline constexpr int kViewerHeight = 900;

// Shows the viewer until it is closed, or takes the pictures and ends; the
// program's exit code. `window` has a current OpenGL 4.6 context.
[[nodiscard]] int RunViewer(GLFWwindow& window, const ViewerOptions& options,
                            std::chrono::steady_clock::time_point started);

}  // namespace mechapunk
