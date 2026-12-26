#pragma once

// How the game starts: its command line, and the world it continues or begins.

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BootAssets.hpp"
#include "GameRenderer.hpp"
#include "LoadingScreen.hpp"
#include "MainMenu.hpp"
#include "UserData.hpp"

#include "mechapunk/sim/World.hpp"

struct GLFWwindow;

namespace mechapunk {

// The camera pose --camera places for the --look-at shots: the orbit point
// on the ground (x, z) in world units, the viewing direction in degrees,
// the distance in world units and the pitch in degrees.
struct CameraPose {
    float x{};
    float z{};
    float yaw{};
    float distance{};
    float pitch{};
};

// A time of day to light the city as, for --look-at.
struct LookAt {
    double minuteOfDay{};
    bool rain{false};
    // Close up: low over the city's middle, 40 m away, to see surfaces.
    bool close{false};
    // Inside: a habitat near the middle opened on its first flat floor.
    bool inside{false};
    // With the navigation debug lines on.
    bool navigation{false};
};

class CityView;

// The habitat of at least two floors nearest `near`, for a --look-at shot
// inside; none when the city has none.
[[nodiscard]] sim::EntityId HabitatNear(const CityView& city, glm::vec3 near);

// The save's name in the working directory before task AJ moved the save to
// the user data directory: the one-time pickup looks for it there, and an
// Options built without ParseOptions still defaults to it.
inline constexpr const char* kLegacySaveName{"mechapunk-save.json"};

struct Options {
    bool startNew{false};
    std::uint64_t seed{1};
    std::uint32_t robots{10000};
    // The save file: ParseOptions resolves it to DefaultSavePath() - the
    // user data directory (task AJ) - unless --save names one; the member
    // default is the name the save used to carry in the working directory.
    std::filesystem::path savePath{kLegacySaveName};
    // --save named the file: the one-time pickup of a working-directory save
    // then leaves the old file alone.
    bool saveGiven{false};
    // A robot to select and follow from the start, by id; 0 for none.
    std::uint64_t follow{0};
    // --plan-metro: a generated city of --robots robots, laid without a metro,
    // whose City Hall plans one night by night (sim::NetworkPlan).
    bool planMetro{false};
    // --town: a seed town that grows (sim::TownSettings), 30 robots unless --robots says.
    bool town{true};
    bool robotsGiven{false};
    // --look-at 05:30,12:00,20:15r: light the city as at each time (r: in
    // rain), screenshot it toward the sun and away from it into
    // screenshots/look-HHMM[r]-toward.png and -away.png, then quit. The
    // simulation runs as usual; only the lighting and sky are set.
    std::vector<LookAt> lookAt;
    // --camera X,Z,YAW,DIST,PITCH: place the orbit camera at this pose for
    // the shots instead of the sun-facing far or close views.
    std::optional<CameraPose> cameraPose;
};

// The options the city chosen at the menu starts with: the launch's, with
// the menu's choice deciding whether a new city is generated - a run started
// with --new still continues its save - and without what the launch asked of
// its first city alone, the robot to follow and the --look-at shots.
// REQ-269
[[nodiscard]] inline Options SessionOptions(const Options& launch,
                                            const MenuChoice& choice) {
    Options session = launch;
    session.startNew = choice.startNew;
    session.follow = 0;
    session.lookAt.clear();
    session.cameraPose.reset();
    return session;
}

// The options, or nothing (and the usage logged) when an argument is wrong.
[[nodiscard]] std::optional<Options> ParseOptions(std::span<char*> arguments);

// Reports the status of each slow step of loading the world, so the loading
// screen can show what is happening. An empty sink does nothing.
// REQ-198
using StatusSink = std::function<void(std::string_view)>;

// Continues the saved world when there is one, otherwise starts a new city.
// Reports the status of each slow step to `status` as the step begins.
[[nodiscard]] sim::World LoadOrCreateWorld(const Options& options,
                                           const StatusSink& status = {});

// The save's standing for the menu (task AJ3, decision 17): none, or one
// at the resolved path (or the working-directory one the one-time pickup
// would move, task AJ1) with the version its head holds - the menu makes
// Continue live and New Game confirm, and warns before Continue when the
// version stands outside the window.
[[nodiscard]] SaveStanding ReadSaveStanding(const Options& options);

// Spawns the updater exe detached when an update stands staged: it waits
// for this process to exit, mirrors the staging payload over the install
// folder and clears the marker (decision 14). main calls it at clean exit,
// after the window is gone; a crash skips it and the marker stays for the
// next clean exit.
void SpawnUpdaterIfStaged();

// What the boot prepared (task AH): the world the worker loaded, the
// assets the loader's workers decoded and imported beside it, and the
// renderer whose GL steps ran under the screen. The Game moves the
// renderer in and keeps the assets - declared before the city view, which
// takes their address and builds its meshes from them - and hands the
// world to the simulation host.
struct BootResult {
    sim::World world;
    BootAssets assets;
    GameRenderer renderer;
    // Still up, for the game to show the city being built (REQ-289).
    std::unique_ptr<LoadingScreen> screen;
};

// Loads the world under the loading screen (task AB, on a worker thread in
// task AC): the world loads on a worker while the boot's assets load on
// NEE's loader workers beside it (task AH), the renderer's GL steps run
// one per frame under the screen once the loads are done (task AH6), and
// the main thread keeps the black window alive - the status of the step
// and a spinner turning under it. The game takes the
// screen down before it makes its own overlay; the window keeps the
// screen's last frame until the game's first frame. A required asset's
// failure ends the boot: it leaves this function as an exception, for
// main to log and exit on.
[[nodiscard]] BootResult LoadWorldOnScreen(GLFWwindow& window,
                                           const Options& options);

}  // namespace mechapunk
