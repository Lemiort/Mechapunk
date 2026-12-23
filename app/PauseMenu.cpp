// The pause menu's buttons: a column in the middle of the window with no
// background, so the city stays in full view around it, placed anew each
// frame and kept out of the ini. What the buttons do is the game's
// (GamePause.cpp).
// REQ-268

#include "PauseMenu.hpp"

#include <imgui.h>

#include "UiTheme.hpp"

namespace mechapunk {
namespace {

constexpr float kButtonWidth = 260.0F;

}  // namespace

PauseAction DrawPauseMenu(const std::string& error) {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2{display.x * 0.5F, display.y * 0.5F},
                            ImGuiCond_Always, ImVec2{0.5F, 0.5F});
    ImGui::Begin("Pause menu", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_AlwaysAutoResize);
    PauseAction action = PauseAction::None;
    const auto button = [&action](const char* label, PauseAction pressed) {
        if (ImGui::Button(label, ImVec2{kButtonWidth, 0.0F})) {
            action = pressed;
        }
    };
    button("Continue", PauseAction::Continue);
    button("Settings", PauseAction::Settings);
    button("Exit to main menu", PauseAction::ExitToMainMenu);
    button("Exit to desktop", PauseAction::ExitToDesktop);
    if (!error.empty()) {
        // Wrapped to the buttons' width, so a long path keeps the column.
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + kButtonWidth);
        ImGui::PushStyleColor(ImGuiCol_Text, theme::kBad);
        ImGui::TextWrapped("%s", error.c_str());
        ImGui::PopStyleColor();
        ImGui::PopTextWrapPos();
    }
    ImGui::End();
    return action;
}

}  // namespace mechapunk
