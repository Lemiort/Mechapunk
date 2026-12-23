#pragma once

// The main menu shown before any world exists (task AJ3), and again when
// the player leaves a city for it (REQ-269): the splash art
// filling the window - cropped where the ratios differ - with the name over
// Continue, New Game - asking first when a save exists, because the city is
// overwritten at the next save, not at the click - Settings, which shows
// the settings screen in the buttons' place (REQ-267), Quit, the version
// in a corner, and the update check's answer (task AJ4) shown while it
// stands. The pure parts are
// header-inline so any test can read them; the class needs the window, its
// current GL context and the ImGui overlay, so its bodies live in
// MainMenu.cpp.

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "GraphicsSettings.hpp"
#include "Updater.hpp"

struct GLFWwindow;
struct ImFont;
class ImGuiOverlay;
class Texture2D;

namespace mechapunk {

struct Options;

// The save's standing for the menu's pre-check (decision 17): no save
// stands; a save stands whose version this game reads - or whose version
// cannot be read, left for the boot to refuse it (Startup.cpp keeps such
// a save as .broken and starts a new city); or a save of a version
// outside the window stands, and Continue warns before it does. The
// version rides along for the warning's text.
enum class SaveState { None, Readable, Stale };

struct SaveStanding {
    SaveState state{SaveState::None};
    std::optional<std::uint64_t> version;
};

// What a save's version says: no version read leaves the boot to handle
// the file; a version inside the window reads; a version outside it is
// stale, older or newer alike.
[[nodiscard]] inline SaveState SaveStateFor(
        std::optional<std::uint64_t> version,
        std::uint64_t oldestSupported, std::uint64_t currentVersion) {
    if (!version) {
        return SaveState::Readable;
    }
    return (*version >= oldestSupported && *version <= currentVersion)
            ? SaveState::Readable
            : SaveState::Stale;
}

// What the menu offers, given the save's standing: a save - readable or
// stale - makes Continue live, and New Game asks before it overwrites the
// city at the next save; the stale save's Continue warns instead of
// proceeding (decision 17).
struct MenuLayout {
    bool canContinue;
    bool confirmNewGame;
};

[[nodiscard]] inline MenuLayout MenuLayoutFor(SaveState state) {
    const bool saveStands = state != SaveState::None;
    return {.canContinue = saveStands, .confirmNewGame = saveStands};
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

// The menu itself, one for the whole run: Run shows it, any number of
// times, with the window's GL context current, and draws frames until the
// player decides or closes the window. What it draws with lives only as
// long as Run, because ImGui allows one overlay at a time and the loading
// screen and the game make their own. The update check (task AJ4) starts
// on a worker when the menu is made, once per run, and its answer is read
// under the mutex each frame; the Update button's click (task AJ5) starts
// the download on a worker of its own, which goes on while a city runs,
// and its state stands beside the check's answer. Destroying the menu
// abandons a transfer still under way.
// REQ-234 REQ-269
class MainMenu {
public:
    // `options` - the launch's, for the save's place - and
    // `graphicsSettings` are main's and outlive the menu.
    MainMenu(GLFWwindow& window, const Options& options,
             GraphicsSettings& graphicsSettings);
    ~MainMenu();
    MainMenu(const MainMenu&) = delete;
    MainMenu& operator=(const MainMenu&) = delete;

    // Shows the menu over the save as it is now until the player decides or
    // closes the window, and returns what they chose.
    [[nodiscard]] MenuChoice Run();

private:
    // What the menu draws with, made and released by Run.
    void OpenScreen();
    void CloseScreen();
    void DrawFrame();
    // The title, the buttons with their questions, and the update.
    void DrawButtons();
    // The settings screen, in the buttons' place.
    void DrawSettings();
    void StartDownload();

    GLFWwindow* window_;
    const Options& options_;
    // The overlay goes before the splash (CloseScreen), restoring the
    // window's GLFW callbacks while the GL context is current.
    std::unique_ptr<ImGuiOverlay> overlay_;
    // The splash, or nothing when the art is missing: the menu then stands
    // on black and works all the same.
    std::unique_ptr<Texture2D> splash_;
    int splashWidth_{};
    int splashHeight_{};
    // The title's face: the UI font at title size on this menu's context's
    // atlas, null when no font file exists - the title then stands on the
    // default face.
    ImFont* titleFont_{};
    // The save's standing (decision 17), read each time the menu opens -
    // the save does not change under it - with the version for the stale
    // save's warning.
    SaveStanding save_;
    bool decided_{false};
    MenuChoice choice_;
    // The player's graphics settings, main's one instance, and whether the
    // settings screen stands in the buttons' place. The menu has no
    // renderer: what Save commits takes effect from the session that
    // follows. The screen's height is last frame's, to centre it by.
    // REQ-266 REQ-267
    GraphicsSettings& graphicsSettings_;
    bool settingsOpen_{false};
    float settingsHeight_{};
    // The update check's answer (task AJ4), written by its worker and read
    // under the mutex each frame.
    std::mutex updateMutex_;
    UpdateCheckResult update;
    // What the Update button's click set in motion (task AJ5), written by
    // the download worker and read under the mutex each frame.
    std::mutex updateFlowMutex_;
    UpdateFlowState flow_{UpdateFlowState::Idle};
    // The workers, declared last so they are joined before the results and
    // the mutexes they wrote to go. The destructor asks both to stop first,
    // so the join waits a second or two, not for the network. REQ-269
    std::jthread updateCheck_;
    std::jthread updateDownload_;
};

}  // namespace mechapunk
