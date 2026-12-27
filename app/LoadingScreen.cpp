// The game's loading screen (LoadingScreen.hpp): a black window with the
// status of the step being loaded.

#include "LoadingScreen.hpp"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>

#include "imgui.h"

namespace mechapunk {
namespace {
// The spinner under the status: a faint ring with a bright arc sweeping
// round it, the arc's start turning with the clock so the ring spins while
// the world loads.
constexpr float kSpinnerRadius = 16.0F;
constexpr float kSpinnerThickness = 2.0F;
constexpr float kSpinnerPeriod = 1.2F;  // seconds for one turn
constexpr float kPi = 3.14159265F;

// REQ-199
void DrawSpinner(ImVec2 center) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddCircle(center, kSpinnerRadius, IM_COL32(255, 255, 255, 40), 0,
                  kSpinnerThickness);
    // ImGui's own clock turns with the wall clock (the overlay feeds it the
    // GLFW time deltas), so the arc sweeps at a steady rate however the
    // frames are paced.
    const float turn =
        static_cast<float>(std::fmod(ImGui::GetTime() / kSpinnerPeriod, 1.0));
    const float start = turn * 2.0F * kPi;
    dl->PathArcTo(center, kSpinnerRadius, start, start + kPi * 0.5F, 16);
    dl->PathStroke(IM_COL32(255, 255, 255, 255), kSpinnerThickness);
}
}  // namespace

LoadingScreen::LoadingScreen(GLFWwindow& window)
    : window_(&window), overlay_(std::make_unique<ImGuiOverlay>(window)) {}

// REQ-196
void LoadingScreen::Show(std::string_view status) {
    // The full-screen opaque window below paints every pixel black, so the
    // framebuffer needs no clear of its own.
    overlay_->BeginFrame();
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos({0.0F, 0.0F});
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0F, 0.0F, 0.0F, 1.0F));
    ImGui::Begin("loading", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoSavedSettings);
    ImGui::SetWindowFontScale(1.5F);
    const char* text = status.data();
    const char* end = text + status.size();
    const ImVec2 size = ImGui::CalcTextSize(text, end);
    // The status and the spinner below it are centred as one group, so the
    // pair sits in the middle of the window however long the text is.
    constexpr float kGap = 22.0F;
    const float groupHeight = size.y + kGap + 2.0F * kSpinnerRadius;
    const float textX = std::max(0.0F, (io.DisplaySize.x - size.x) * 0.5F);
    const float textY = std::max(0.0F, (io.DisplaySize.y - groupHeight) * 0.5F);
    ImGui::SetCursorPosX(textX);
    ImGui::SetCursorPosY(textY);
    ImGui::TextUnformatted(text, end);
    DrawSpinner(ImVec2(io.DisplaySize.x * 0.5F,
                       textY + size.y + kGap + kSpinnerRadius));
    ImGui::End();
    ImGui::PopStyleColor();
    overlay_->Render();
    glfwSwapBuffers(window_);
    if (history_.empty() || history_.back().status != status) {
        history_.push_back({.status = std::string(status)});
    }
    ++history_.back().frames;
    glfwPollEvents();
}

}  // namespace mechapunk