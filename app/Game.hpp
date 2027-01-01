#pragma once

// The Game class: the window, input, camera, panels and save files of one
// running game. The declarations and the constants live here; the bodies are
// split by topic: GameWindow.cpp (the run loop and input), GameSelection.cpp
// (what a click or the inspector selects, and the camera that follows),
// GamePanels.cpp (drawing a frame and the City panel), GamePause.cpp (the
// pause menu, its settings screen and leaving) and GameLookAt.cpp (the
// --look-at shots and the screenshots).

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BootAssets.hpp"
#include "RobotCast.hpp"
#include "CityView.hpp"
#include "GameRenderer.hpp"
#include "GraphicsSettings.hpp"
#include "ImGuiOverlay.hpp"
#include "LabLines.hpp"
#include "OrbitCamera.hpp"
#include "PauseMenu.hpp"
#include "Rain.hpp"
#include "RenderQueue.hpp"
#include "Scene.hpp"
#include "SimulationHost.hpp"
#include "Statistics.hpp"
#include "Startup.hpp"

struct GLFWwindow;

namespace mechapunk {

constexpr int kWindowWidth = 1600;
constexpr int kWindowHeight = 900;
// Speeds for keys 1 to 6; at x1 a game minute takes two real seconds.
// Times real time: at x1 a game minute takes a real minute.
constexpr std::array<double, 8> kSpeeds{1.0,    2.0,     10.0,    100.0,
                                        1000.0, 10000.0, 100000.0, 1000000.0};
// The "Force rain" test aid's starting amount: a heavy spell (the weather's
// rain runs 0 to sim::kMaxRain, 100, with a downpour from 85).
// REQ-206
constexpr std::uint32_t kForceRain{80U};
constexpr double kOrbitDegreesPerPixel = 0.25;
constexpr float kPanPerSecond = 40.0F;
constexpr double kMessageSeconds = 3.0;
// Pixels the cursor may move between press and release for a click.
constexpr double kClickTolerance = 6.0;
// Looking into a building: close and steep, so walls hide little.
constexpr float kInteriorDistance = 2.2F;
// The station's hall is seen whole.
constexpr float kHallDistance = 7.0F;
constexpr float kInteriorPitch = 58.0F;
// Looking at one robot.
constexpr float kRobotViewDistance = 0.8F;
constexpr double kWorldDoubleClickSeconds = 0.4;
// Robots outdoors grow with camera distance to stay visible.
constexpr float kFigureScalePerUnit = 0.12F;
constexpr float kMaxFigureScale = 6.0F;
// UI font shipped with the imgui package, copied next to the game.

class Game {
 public:
    // `graphicsSettings` is main's and outlives the game.
    Game(GLFWwindow& window, const Options& options, BootResult boot,
         GraphicsSettings& graphicsSettings);
    ~Game();
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;
    Game(Game&&) = delete;
    Game& operator=(Game&&) = delete;

    [[nodiscard]] GameOutcome Run();

 private:
    static Game* From(GLFWwindow* window);

    static void OnKey(GLFWwindow* window, int key, int /*scancode*/, int action,
                      int /*mods*/);

    static void OnScroll(GLFWwindow* window, double /*x*/, double y);

    static void OnResize(GLFWwindow* window, int width, int height);

    void Key(int key, int action);

    void HandleHeldInput(float seconds);

    void Click(double cursorX, double cursorY);

    void OpenBuilding(sim::EntityId building);

    void ChangeFloor(int delta);

    // Applies a selection chosen in the inspector, moving the camera to the
    // building and floor it shows. An organization alone is selected in place:
    // it keeps the open building, floor and camera, so the city view does not
    // jump; any concrete object clears it. The gang page is kept or cleared
    // the same way: a gang link names its turf to move the camera, and the
    // gang goes with it so the page does not turn into the building's.
    void ApplySelection(const Selection& asked);
    // Adds the station to the selection of a car in its hall.
    void OpenStationOf(Selection& selection) const;

    // Starts a skip to the selected robot's next event, or stops the one under way.
    void ToggleSkip();
    // Opens the building and floor the robot or car the camera is locked on is
    // in, moving or not, or closes the open building while it is outdoors.
    void KeepLockedInView(const WorldFrame& frame, double renderTick);

    void RenderFrame();

    // Pauses the city and opens the pause menu; closing it restores the
    // pause from before. REQ-268
    void OpenPauseMenu();
    void ClosePauseMenu();

    // Esc while a menu is open: Cancel in the settings, else close.
    void MenuEscape();

    // Draws the menu that is open, in the panels' place.
    void DrawMenu();
    void DrawSettingsScreen();

    // Back to the pause menu with the committed look in effect.
    void CloseSettings();

    // Saves the city before leaving; false, with the menu saying why,
    // when it cannot be saved.
    [[nodiscard]] bool SaveToLeave(GameOutcome target);

    // The City panel, the statistics and the inspector, and what the
    // player picks in them.
    void DrawPanels(const WorldFrame* frame, double renderTick);

    void DrawStatusWindow(const WorldFrame* frame, double renderTick);

    // Sets the lighting and camera for the current --look-at shot; false once
    // every shot is taken.
    bool StepLook();

    void SaveLookShot();

    void TakeScreenshot();

    void ShowMessage(std::string message);

    static void LogFailure(const std::exception_ptr& failure);

    GLFWwindow& window_;
    std::filesystem::path savePath_;
    int width_{kWindowWidth};
    int height_{kWindowHeight};
    // What the boot prepared on NEE's loader workers (BootAssets.hpp):
    // declared before the renderer, whose constructor takes their address
    // and consumes them, so they outlive it.
    BootAssets assets_;
    GameRenderer renderer_;
    Scene scene_;
    RenderQueue queue_;
    SimulationHost host_;
    CityView city_;
    RobotCast cast_;  // REQ-282
    std::unique_ptr<LabLines> lines_;  // The navigation lines' drawing.
    OrbitCamera camera_;
    std::unique_ptr<RainEffect> rain_;
    double lastFrameAt_{0.0};
    std::unique_ptr<ImGuiOverlay> overlay_;
    bool wasDragging_{false};
    bool pressOnUi_{false};
    bool leftWasDown_{false};
    double clickTravel_{};
    double lastCursorX_{};
    double lastCursorY_{};
    std::string message_;
    double messageUntil_{};
    // When a robot was last picked in the inspector, and when the world was
    // last clicked, to tell double-clicks.
    sim::EntityId pickedRobot_;
    double pickedAt_{-1.0};
    double worldClickAt_{-1.0};
    // The camera stays on the selected robot or car.
    // REQ-345
    bool cameraLocked_{false};
    FollowedFloor followedFloor_;
    // The robot or the car to move the camera to once it has been drawn.
    sim::EntityId jumpTo_;
    std::optional<TrainCar> jumpToCar_;
    bool screenshotRequested_{false};
    // --look-at: the shots to take, the one being set up, and the lighting it
    // overrides.
    std::vector<LookAt> looks_;
    // The --camera pose the shots place the camera at, when given.
    std::optional<CameraPose> cameraPose_;
    // The camera's distance and pitch before the first shot, for the far ones.
    std::optional<std::pair<float, float>> lookView_;
    std::optional<glm::vec3> lookTarget_;

    std::size_t lookIndex_{};
    int lookFrames_{};
    bool lookShot_{false};
    std::optional<double> dayMinuteOverride_;
    std::optional<float> overcastOverride_;
    // The status panel's "Force rain" test aid: the weather's rain it
    // overrides; empty, the city's weather rules.
    std::optional<std::uint32_t> rainOverride_{};
    Selection selection_;
    StatisticsView statistics_;
    // The player's graphics settings, main's one instance, which the pause
    // menu's settings screen edits. REQ-267
    GraphicsSettings& graphicsSettings_;
    PauseMenu pauseMenu_;
    std::uint64_t cityVersion_{};
};

}  // namespace mechapunk
