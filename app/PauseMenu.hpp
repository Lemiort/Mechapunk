#pragma once

// The pause menu of a running city (specs/002-pause-settings-screens): Esc
// pauses the city and opens it, and its buttons continue, open the settings
// or save and leave. The state is header-inline and free of ImGui so any test
// can read it; the buttons are drawn in PauseMenu.cpp, and GamePause.cpp ties
// both to the game - its pause, its look and its save.

#include <cstdint>
#include <string>
#include <utility>

#include "CityView.hpp"

namespace mechapunk {

// What stands over the city.
// REQ-268
enum class MenuScreen { Closed, Pause, Settings };

// The pause menu's button pressed this frame, if any.
// REQ-268
enum class PauseAction { None, Continue, Settings, ExitToDesktop };

// Which screen stands, the city's pause from before the menu opened, the
// exit asked for and the last save's failure.
// REQ-268
class PauseMenu {
public:
    [[nodiscard]] MenuScreen Screen() const { return screen_; }
    [[nodiscard]] bool IsOpen() const { return screen_ != MenuScreen::Closed; }
    // Why the last exit stayed; empty when nothing failed.
    [[nodiscard]] const std::string& Error() const { return error_; }

    // Opens the menu over a city that was paused or not; the caller pauses it.
    void Open(bool wasPaused) {
        wasPaused_ = wasPaused;
        screen_ = MenuScreen::Pause;
    }

    // Back to the city: the pause to restore.
    [[nodiscard]] bool Close() {
        error_.clear();
        screen_ = MenuScreen::Closed;
        return wasPaused_;
    }

    void OpenSettings() {
        error_.clear();
        screen_ = MenuScreen::Settings;
    }

    void CloseSettings() { screen_ = MenuScreen::Pause; }

    // An exit is asked for while the frame is drawn and taken once after it,
    // when the city can be saved.
    void RequestExit() { exitRequested_ = true; }
    [[nodiscard]] bool TakeExit() {
        return std::exchange(exitRequested_, false);
    }

    // The city could not be saved, so the game stays and says why.
    void ExitFailed(std::string error) { error_ = std::move(error); }

private:
    MenuScreen screen_{MenuScreen::Closed};
    bool wasPaused_{false};
    bool exitRequested_{false};
    std::string error_;
};

// Whether the player has anything selected: Esc clears it before it opens the
// menu. A floor alone shows nothing.
// REQ-268
[[nodiscard]] inline bool AnythingSelected(const Selection& selection) {
    return selection.building.IsValid() || selection.room.IsValid() ||
           selection.robot.IsValid() || selection.organization.IsValid() ||
           selection.gang.IsValid() || selection.project.IsValid() ||
           selection.line != UINT32_MAX || selection.station != UINT32_MAX;
}

// The selection one Esc later: out of the room or the robot first, keeping
// the building open around it, then out of the rest.
// REQ-268
[[nodiscard]] inline Selection SteppedBack(Selection selection) {
    if (!selection.robot.IsValid() && !selection.room.IsValid()) {
        return {};
    }
    selection.robot = {};
    selection.room = {};
    return selection;
}

// Draws the pause menu's buttons over the city, with the error under them.
// REQ-268
[[nodiscard]] PauseAction DrawPauseMenu(const std::string& error);

}  // namespace mechapunk
