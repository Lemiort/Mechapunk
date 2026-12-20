#pragma once

// The main menu shown before any world exists (task AJ3): the splash art
// filling the window - cropped where the ratios differ - with Continue,
// New Game - asking first when a save exists, because the city is
// overwritten at the next save, not at the click - Quit, the version in a
// corner, and the update check's answer (task AJ4) shown while it stands.
// The pure parts are header-inline so any test can read them; the class
// needs the window, its current GL context and the ImGui overlay, so its
// bodies live in MainMenu.cpp.

#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "Updater.hpp"

struct GLFWwindow;
class ImGuiOverlay;
class Texture2D;

namespace mechapunk {

struct Options;

// What the menu offers, given whether a save is available (one at the
// resolved path, or the working-directory one the one-time pickup would
// move): a save makes Continue live, and New Game asks before it
// overwrites the city at the next save.
struct MenuLayout {
    bool canContinue;
    bool confirmNewGame;
};

[[nodiscard]] inline MenuLayout MenuLayoutFor(bool saveAvailable) {
    return {.canContinue = saveAvailable, .confirmNewGame = saveAvailable};
}

// What the New Game confirmation's answer decides: yes starts the new
// city, no stays on the menu.
enum class NewGameOutcome { Start, Cancel };

[[nodiscard]] inline NewGameOutcome NewGameOutcomeFor(bool answeredYes) {
    return answeredYes ? NewGameOutcome::Start : NewGameOutcome::Cancel;
}

// What the menu decided, for main to act on: proceed to the world - as a
// continue or as a new city - or quit. The defaults quit.
struct MenuChoice {
    bool proceed{false};
    bool startNew{false};
};

// The menu itself. Make it while the window's GL context is current; Run
// draws frames until the player decides or closes the window. The update
// check (task AJ4) starts on a worker when the menu is made, once per
// start, and its answer is read under the mutex each frame.
class MainMenu {
public:
    explicit MainMenu(GLFWwindow& window, const Options& options);
    ~MainMenu();
    MainMenu(const MainMenu&) = delete;
    MainMenu& operator=(const MainMenu&) = delete;

    // Runs the menu until the player decides or closes the window, and
    // returns what they chose.
    [[nodiscard]] MenuChoice Run();

private:
    void DrawFrame();

    GLFWwindow* window_;
    // The overlay is destroyed first (the destructor), restoring the
    // window's GLFW callbacks while the GL context is current.
    std::unique_ptr<ImGuiOverlay> overlay_;
    // The splash, or nothing when the art is missing: the menu then stands
    // on black and works all the same.
    std::unique_ptr<Texture2D> splash_;
    int splashWidth_{};
    int splashHeight_{};
    bool saveAvailable_{};
    bool decided_{false};
    MenuChoice choice_;
    // The update check's answer (task AJ4), written by the worker and read
    // under the mutex each frame. The worker is declared last so the
    // destructor joins it before the result and the mutex go: the check is
    // a small JSON request that finishes in seconds, so the join is
    // instant in practice; on a hung network it waits out the download's
    // timeouts rather than leave a worker writing into a destroyed menu.
    std::mutex updateMutex_;
    UpdateCheckResult update;
    std::jthread updateCheck_;
};

}  // namespace mechapunk
