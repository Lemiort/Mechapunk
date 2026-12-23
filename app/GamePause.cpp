// The game behind its pause menu: opening it pauses the city and closing it
// restores the pause from before, the settings screen previews its draft on
// the city, and an exit saves the city first and stays when that fails. The
// input a menu blocks is in GameWindow.cpp, the panels it hides in
// GamePanels.cpp.
// REQ-268
#include <spdlog/spdlog.h>

#include <algorithm>
#include <format>

#include "Game.hpp"
#include "UiTheme.hpp"

namespace mechapunk {
namespace {

constexpr float kMenuMargin = 10.0F;
// The settings screen's backing: enough to read the controls by, with the
// city still showing through. Nothing else of the view is dimmed.
constexpr float kSettingsAlpha = 0.6F;

}  // namespace

void Game::OpenPauseMenu() {
    pauseMenu_.Open(host_.IsPaused());
    host_.SetPaused(true);
}

void Game::ClosePauseMenu() { host_.SetPaused(pauseMenu_.Close()); }

void Game::CloseSettings() {
    renderer_.SetRenderSettings(graphicsSettings_.Committed());
    pauseMenu_.CloseSettings();
}

void Game::MenuEscape() {
    if (pauseMenu_.Screen() == MenuScreen::Settings) {
        graphicsSettings_.Cancel();
        CloseSettings();
    } else {
        ClosePauseMenu();
    }
}

void Game::DrawMenu() {
    if (pauseMenu_.Screen() == MenuScreen::Settings) {
        DrawSettingsScreen();
        return;
    }
    switch (DrawPauseMenu(pauseMenu_.Error())) {
        case PauseAction::None:
            break;
        case PauseAction::Continue:
            ClosePauseMenu();
            break;
        case PauseAction::Settings:
            graphicsSettings_.Open();
            pauseMenu_.OpenSettings();
            break;
        case PauseAction::ExitToMainMenu:
            pauseMenu_.RequestExit(GameOutcome::MainMenu);
            break;
        case PauseAction::ExitToDesktop:
            pauseMenu_.RequestExit(GameOutcome::Desktop);
            break;
    }
}

// The settings screen as a column at the left edge, as tall as its controls
// and scrolling when the window is shorter; the city beside it shows every
// change of the draft at once.
void Game::DrawSettingsScreen() {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float width =
        std::max(1.0F, std::min(kSettingsWidth, display.x - 2.0F * kMenuMargin));
    const float maxHeight = std::max(1.0F, display.y - 2.0F * kMenuMargin);
    ImGui::SetNextWindowPos(ImVec2{kMenuMargin, kMenuMargin});
    ImGui::SetNextWindowSize(ImVec2{width, 0.0F});
    ImGui::SetNextWindowSizeConstraints(ImVec2{width, 0.0F},
                                        ImVec2{width, maxHeight});
    ImGui::SetNextWindowBgAlpha(kSettingsAlpha);
    ImGui::Begin("Settings", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextColored(theme::kTitle, "Settings");
    const SettingsScreenResult result = graphicsSettings_.DrawBody();
    ImGui::End();
    if (result.action != SettingsAction::None) {
        CloseSettings();
    } else if (result.changed) {
        renderer_.SetRenderSettings(graphicsSettings_.Draft());
    }
}

// Saves while the simulation still runs, paused under the menu, so a failed
// save leaves a city to go back to.
bool Game::SaveToLeave(GameOutcome target) {
    const char* exit = target == GameOutcome::MainMenu ? "Exit to main menu"
                                                       : "Exit to desktop";
    if (auto saved = host_.Save(savePath_); !saved) {
        spdlog::error("{}: saving failed: {}", exit, saved.error());
        pauseMenu_.ExitFailed(std::format("Save failed: {}", saved.error()));
        return false;
    }
    spdlog::info("{} (pause menu): saved {}", exit, savePath_.string());
    return true;
}

}  // namespace mechapunk
