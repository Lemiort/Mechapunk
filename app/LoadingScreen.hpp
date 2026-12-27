#pragma once

// The game's loading screen (task AB, turned in task AC): while the world
// loads and the game is prepared - the seconds between the window appearing
// and its first frame - a black window shows one line of status with a
// spinner turning under it, so the screen is never static. It owns an ImGui
// overlay of its own (ImGui allows one context per thread, and the engine
// one overlay at a time), so it is destroyed before the game's own overlay
// is made; until then the window keeps its last frame.

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ImGuiOverlay.hpp"

struct GLFWwindow;

namespace mechapunk {

class LoadingScreen {
public:
    explicit LoadingScreen(GLFWwindow& window);
    LoadingScreen(const LoadingScreen&) = delete;
    LoadingScreen& operator=(const LoadingScreen&) = delete;

    // Shows the status: a full-screen black window draws the status centred
    // in it and a little larger than the UI's, with the spinner turning
    // under it, then the frame is swapped and the window's events polled.
    // Between calls the window keeps the last frame.
    void Show(std::string_view status);

    // Every status shown, in order, with the frames it stood for.
    struct Shown {
        std::string status;
        int frames{0};
    };
    [[nodiscard]] const std::vector<Shown>& History() const { return history_; }

private:
    GLFWwindow* window_{};
    std::unique_ptr<ImGuiOverlay> overlay_;
    std::vector<Shown> history_;
};

}  // namespace mechapunk