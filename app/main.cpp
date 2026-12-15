// Mechapunk: observe a simulated cyberpunk city. The simulation runs on its
// own thread; this file owns the window, input, overlay and save files.
#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <expected>
#include <filesystem>
#include <format>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/matrix.hpp>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "CityView.hpp"
#include "LabLines.hpp"
#include "GameRenderer.hpp"
#include "ImGuiOverlay.hpp"
#include "Inspector.hpp"
#include "OrbitCamera.hpp"
#include "Statistics.hpp"
#include "RenderQueue.hpp"
#include "Scene.hpp"
#include "Screenshot.hpp"
#include "SimulationHost.hpp"
#include "UiTheme.hpp"
#include "Startup.hpp"
#include "imgui.h"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Weather.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

using namespace mechapunk;

constexpr int kWindowWidth = 1600;
constexpr int kWindowHeight = 900;
// Speeds for keys 1 to 6; at x1 a game minute takes two real seconds.
// Times real time: at x1 a game minute takes a real minute.
constexpr std::array<double, 8> kSpeeds{1.0,    2.0,     10.0,    100.0,
                                        1000.0, 10000.0, 100000.0, 1000000.0};
constexpr double kOrbitDegreesPerPixel = 0.25;
constexpr float kPanPerSecond = 40.0F;
constexpr double kMessageSeconds = 3.0;
// Pixels the cursor may move between press and release for a click.
constexpr double kClickTolerance = 6.0;
// Looking into a building: close and steep, so walls hide little.
constexpr float kInteriorDistance = 2.2F;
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
    Game(GLFWwindow& window, const Options& options, sim::World world)
        : window_(window),
          savePath_(options.savePath),
          renderer_(kWindowWidth, kWindowHeight),
          host_(std::move(world)),
          city_(host_.City(), host_.Seed(), renderer_.Assets()),
          camera_(city_.Center(), city_.Extent() * 1.1F),
          rain_(renderer_.MakeRain(CityView::kUnitsPerMeter)),
          lastFrameAt_(glfwGetTime()),
          looks_(options.lookAt) {
        city_.AddLights(scene_);
        if (!looks_.empty()) {
            // Low, to show the sky over the whole city.
            camera_.SetPitch(OrbitCamera::kMinPitch);
        }
        if (options.follow != 0) {
            selection_.robot = sim::EntityId{options.follow};
            following_ = true;
            jumpTo_ = selection_.robot;
        }
        glfwSetWindowUserPointer(&window_, this);
        glfwSetKeyCallback(&window_, &Game::OnKey);
        glfwSetScrollCallback(&window_, &Game::OnScroll);
        glfwSetFramebufferSizeCallback(&window_, &Game::OnResize);
        glfwGetFramebufferSize(&window_, &width_, &height_);
        renderer_.Resize(width_, height_);
        // After the game's own callbacks: ImGui forwards events to them.
        overlay_ = std::make_unique<ImGuiOverlay>(
            window_, ImGuiOverlaySettings{.iniFile = "mechapunk-ui.ini"});
        theme::Apply();
    }

    ~Game() {
        // Restores the game's callbacks while the GL context is current.
        overlay_.reset();
        glfwSetWindowUserPointer(&window_, nullptr);
    }
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;
    Game(Game&&) = delete;
    Game& operator=(Game&&) = delete;

    int Run() {
        auto last = std::chrono::steady_clock::now();
        while (glfwWindowShouldClose(&window_) == 0) {
            const auto now = std::chrono::steady_clock::now();
            const auto seconds =
                std::chrono::duration<float>(now - last).count();
            last = now;
            if (const auto failure = host_.Failure()) {
                LogFailure(failure);
                return EXIT_FAILURE;
            }
            HandleHeldInput(seconds);
            if (!looks_.empty() && !StepLook()) {
                break;
            }
            if (width_ > 0 && height_ > 0) {
                RenderFrame();
                if (lookShot_) {
                    lookShot_ = false;
                    SaveLookShot();
                }
                if (screenshotRequested_) {
                    // Read the finished frame before it is swapped away.
                    screenshotRequested_ = false;
                    TakeScreenshot();
                }
                glfwSwapBuffers(&window_);
            }
            glfwPollEvents();
        }
        host_.Stop();
        if (auto saved = host_.Save(savePath_); !saved) {
            spdlog::error("Saving on exit failed: {}", saved.error());
            return EXIT_FAILURE;
        }
        spdlog::info("Saved {}", savePath_.string());
        return EXIT_SUCCESS;
    }

private:
    static Game* From(GLFWwindow* window) {
        return static_cast<Game*>(glfwGetWindowUserPointer(window));
    }

    static void OnKey(GLFWwindow* window, int key, int /*scancode*/, int action,
                      int /*mods*/) {
        if (Game* game = From(window); game != nullptr) {
            game->Key(key, action);
        }
    }

    static void OnScroll(GLFWwindow* window, double /*x*/, double y) {
        if (Game* game = From(window);
            game != nullptr && !game->overlay_->WantsMouse()) {
            game->camera_.Zoom(static_cast<float>(y));
        }
    }

    static void OnResize(GLFWwindow* window, int width, int height) {
        if (Game* game = From(window); game != nullptr) {
            game->width_ = width;
            game->height_ = height;
            game->renderer_.Resize(width, height);
        }
    }

    void Key(int key, int action) {
        if (action == GLFW_RELEASE || overlay_->WantsKeyboard()) {
            return;
        }
        if (key == GLFW_KEY_N) {
            host_.RequestStep();  // Repeats while held.
        }
        if (action != GLFW_PRESS) {
            return;
        }
        if (key == GLFW_KEY_ESCAPE) {
            // Step back out of the selection before quitting.
            if (selection_.robot.IsValid() || selection_.room.IsValid()) {
                selection_.robot = {};
                selection_.room = {};
            } else if (selection_.building.IsValid()) {
                selection_ = {};
            } else {
                glfwSetWindowShouldClose(&window_, GLFW_TRUE);
            }
        } else if (key == GLFW_KEY_E || key == GLFW_KEY_PAGE_UP) {
            ChangeFloor(1);
        } else if (key == GLFW_KEY_Q || key == GLFW_KEY_PAGE_DOWN) {
            ChangeFloor(-1);
        } else if (key == GLFW_KEY_SPACE) {
            host_.SetPaused(!host_.IsPaused());
        } else if (key >= GLFW_KEY_1 &&
                   key < GLFW_KEY_1 + static_cast<int>(kSpeeds.size())) {
            host_.SetSpeed(
                kSpeeds.at(static_cast<std::size_t>(key - GLFW_KEY_1)));
        } else if (key == GLFW_KEY_F) {
            following_ = !following_ && selection_.robot.IsValid();
        } else if (key == GLFW_KEY_T) {
            statistics_.open = !statistics_.open;
        } else if (key == GLFW_KEY_F12) {
            screenshotRequested_ = true;
        } else if (key == GLFW_KEY_F5) {
            auto saved = host_.Save(savePath_);
            ShowMessage(saved ? std::format("Saved {}", savePath_.string())
                              : std::format("Save failed: {}", saved.error()));
        }
    }

    void HandleHeldInput(float seconds) {
        const bool uiKeyboard = overlay_->WantsKeyboard();
        const auto held = [&](int key) {
            return !uiKeyboard && glfwGetKey(&window_, key) == GLFW_PRESS;
        };
        const float step = kPanPerSecond * seconds;
        float right = 0.0F;
        float forward = 0.0F;
        if (held(GLFW_KEY_W) || held(GLFW_KEY_UP)) {
            forward += step;
        }
        if (held(GLFW_KEY_S) || held(GLFW_KEY_DOWN)) {
            forward -= step;
        }
        if (held(GLFW_KEY_D) || held(GLFW_KEY_RIGHT)) {
            right += step;
        }
        if (held(GLFW_KEY_A) || held(GLFW_KEY_LEFT)) {
            right -= step;
        }
        if (right != 0.0F || forward != 0.0F) {
            camera_.Pan(right, forward);
            following_ = false;  // Moving the camera away stops following.
            trainFollowed_.reset();
        }

        double x = 0.0;
        double y = 0.0;
        glfwGetCursorPos(&window_, &x, &y);
        const bool buttonDown =
            glfwGetMouseButton(&window_, GLFW_MOUSE_BUTTON_LEFT) ==
                GLFW_PRESS ||
            glfwGetMouseButton(&window_, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
        // A press that starts over a window belongs to the UI until release.
        if (buttonDown && !wasDragging_) {
            pressOnUi_ = overlay_->WantsMouse();
        }
        const bool dragging = buttonDown && !pressOnUi_;
        if (dragging && wasDragging_) {
            camera_.Orbit(
                static_cast<float>(-(x - lastCursorX_) * kOrbitDegreesPerPixel),
                static_cast<float>((y - lastCursorY_) * kOrbitDegreesPerPixel));
        }
        // A left press and release with little movement is a click, not a
        // drag.
        const bool leftDown =
            glfwGetMouseButton(&window_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        if (leftDown && !leftWasDown_) {
            clickTravel_ = 0.0;
        } else if (leftDown) {
            clickTravel_ +=
                std::abs(x - lastCursorX_) + std::abs(y - lastCursorY_);
        } else if (leftWasDown_ && clickTravel_ < kClickTolerance &&
                   !pressOnUi_) {
            Click(x, y);
        }
        leftWasDown_ = leftDown;
        wasDragging_ = buttonDown;
        lastCursorX_ = x;
        lastCursorY_ = y;
    }

    void Click(double cursorX, double cursorY) {
        int windowWidth = 0;
        int windowHeight = 0;
        glfwGetWindowSize(&window_, &windowWidth, &windowHeight);
        if (windowWidth <= 0 || windowHeight <= 0) {
            return;
        }
        // Unproject the cursor to a ray through the scene.
        const Camera camera = camera_.MakeCamera(width_, height_);
        const glm::mat4 inverse =
            glm::inverse(camera.GetViewProjectionMatrix());
        const auto ndcX =
            static_cast<float>((2.0 * cursorX / windowWidth) - 1.0);
        const auto ndcY =
            static_cast<float>(1.0 - (2.0 * cursorY / windowHeight));
        glm::vec4 nearPoint = inverse * glm::vec4{ndcX, ndcY, -1.0F, 1.0F};
        glm::vec4 farPoint = inverse * glm::vec4{ndcX, ndcY, 1.0F, 1.0F};
        nearPoint /= nearPoint.w;
        farPoint /= farPoint.w;
        const Ray ray{.origin = glm::vec3(nearPoint),
                      .direction = glm::normalize(glm::vec3(farPoint) -
                                                  glm::vec3(nearPoint))};

        const auto pick = city_.PickAt(ray);
        if (!pick) {
            selection_ = {};
        } else if (pick->robot.IsValid()) {
            // Clicking the selected robot again quickly looks at it.
            if (pick->robot == selection_.robot &&
                glfwGetTime() - worldClickAt_ < kWorldDoubleClickSeconds) {
                jumpTo_ = pick->robot;
            }
            worldClickAt_ = glfwGetTime();
            selection_.robot = pick->robot;
            selection_.room = {};
            selection_.organization = {};
        } else if (pick->room.IsValid()) {
            selection_.room = pick->room;
            selection_.robot = {};
            selection_.organization = {};
        } else if (pick->building != selection_.building) {
            OpenBuilding(pick->building);
        } else {
            selection_.room = {};
            selection_.robot = {};
            selection_.organization = {};
        }
    }

    void OpenBuilding(sim::EntityId building) {
        // Habitats open on their first apartment floor, above the stores.
        const sim::Building* found = city_.City().FindBuilding(building);
        const bool habitat =
            found != nullptr && found->kind == sim::BuildingKind::Habitat;
        selection_ = {.building = building,
                      .floor = habitat && found->floors > 1 ? 1U : 0U};
        camera_.Focus(city_.FloorCenter(building, selection_.floor),
                      kInteriorDistance);
        camera_.SetPitch(kInteriorPitch);
    }

    void ChangeFloor(int delta) {
        if (!selection_.building.IsValid()) {
            return;
        }
        const auto floors = static_cast<int>(city_.Floors(selection_.building));
        const int floor = std::clamp(static_cast<int>(selection_.floor) + delta,
                                     0, floors - 1);
        selection_.floor = static_cast<std::uint32_t>(floor);
        // The selected room may be on another floor now.
        selection_.room = {};
        camera_.FocusTarget(
            city_.FloorCenter(selection_.building, selection_.floor));
    }

    // Applies a selection chosen in the inspector, moving the camera to the
    // building and floor it shows. An organization alone is selected in place:
    // it keeps the open building, floor and camera, so the city view does not
    // jump; any concrete object clears it. The gang page is kept or cleared
    // the same way: a gang link names its turf to move the camera, and the
    // gang goes with it so the page does not turn into the building's.
    void ApplySelection(const Selection& next) {
        if (next.organization.IsValid() && !next.robot.IsValid() &&
            !next.room.IsValid() && !next.building.IsValid()) {
            selection_.organization = next.organization;
            selection_.robot = {};
            selection_.room = {};
            // A page selected in place names no gang and no project, so neither
            // page is what the player is looking at any more.
            selection_.gang = {};
            selection_.project = {};
            return;
        }
        if (!next.building.IsValid()) {
            selection_ = next;
            selection_.organization = {};
            return;
        }
        if (next.building != selection_.building) {
            OpenBuilding(next.building);
        }
        const std::uint32_t floors = city_.Floors(next.building);
        selection_.floor = std::min(next.floor, floors > 0 ? floors - 1 : 0);
        selection_.room = next.room;
        selection_.robot = next.robot;
        selection_.organization = {};
        // OpenBuilding replaced the whole selection, so the gang has to be
        // put back: a gang link names its turf to move the camera and the
        // gang to choose the page, and both must survive. A project link
        // names its building and the project the same way.
        selection_.gang = next.gang;
        selection_.project = next.project;
        camera_.FocusTarget(
            city_.FloorCenter(selection_.building, selection_.floor));
    }

    // Opens the building and floor the followed robot is in, or closes the
    // open building while it walks the streets.
    void KeepFollowedRobotInView(const WorldFrame& frame) {
        const RobotFrame* robot =
            SimulationHost::FindRobot(frame, selection_.robot);
        if (robot == nullptr) {
            following_ = false;
            return;
        }
        if (robot->activity == sim::RobotActivity::Walking) {
            if (selection_.building.IsValid()) {
                selection_ = {.robot = selection_.robot};
            }
            return;
        }
        const auto room = city_.Rooms().Find(robot->location);
        if (room && (selection_.building != room->building->id ||
                     selection_.floor != room->room->floor)) {
            selection_ = {.building = room->building->id,
                          .floor = room->room->floor,
                          .robot = selection_.robot};
        }
    }

    void RenderFrame() {
        const auto frame = host_.LatestFrame();
        const double renderTick = host_.RenderTick();

        overlay_->BeginFrame();
        // The first click on a robot's name opens its page in the inspector,
        // so the second click of a double-click lands on whatever is there
        // now. Take it as "look at" and keep it from reaching that widget.
        ImGuiIO& io = ImGui::GetIO();
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) &&
            overlay_->WantsMouse() && selection_.robot.IsValid() &&
            selection_.robot == pickedRobot_ &&
            ImGui::GetTime() - pickedAt_ < io.MouseDoubleClickTime) {
            jumpTo_ = selection_.robot;
            io.MouseClicked[ImGuiMouseButton_Left] = false;
            io.MouseDoubleClicked[ImGuiMouseButton_Left] = false;
        }
        DrawStatusWindow(frame.get(), renderTick);
        // A selected robot that was scrapped is gone.
        if (frame != nullptr && selection_.robot.IsValid() &&
            SimulationHost::FindRobot(*frame, selection_.robot) == nullptr) {
            selection_.robot = {};
            following_ = false;
        }
        if (frame != nullptr && frame->cityVersion != cityVersion_ && frame->city != nullptr) {
            city_.UpdateCity(*frame->city, frame->projects);  // Units opened or closed.
            cityVersion_ = frame->cityVersion;
        }
        if (frame != nullptr) {
            if (const auto picked = DrawStatistics(statistics_, *frame, city_)) {
                ApplySelection(picked->selection);
                jumpTo_ = picked->selection.robot;
            }
            if (const auto next = DrawInspector(selection_, *frame, city_,
                                                host_, following_)) {
                ApplySelection(next->selection);
                trainFollowed_ = next->jumpToTrain;
                trainJump_ = next->jumpToTrain.has_value();
                if (trainJump_) {
                    following_ = false;
                }
                if (next->jumpToStation) {
                    following_ = false;
                    camera_.Focus(city_.StationPosition(*next->jumpToStation), kRobotViewDistance * 2.0F);
                }
                if (next->jumpToRobot) {
                    jumpTo_ = next->selection.robot;
                } else if (next->selection.robot.IsValid()) {
                    pickedRobot_ = next->selection.robot;
                    pickedAt_ = ImGui::GetTime();
                }
            }
        }
        following_ = following_ && selection_.robot.IsValid();
        if (following_ && frame != nullptr) {
            KeepFollowedRobotInView(*frame);
        }

        const double now = glfwGetTime();
        const auto frameSeconds = static_cast<float>(now - lastFrameAt_);
        lastFrameAt_ = now;
        queue_.Clear();
        if (frame != nullptr) {
            const float figureScale =
                std::clamp(camera_.Distance() * kFigureScalePerUnit, 1.0F,
                           kMaxFigureScale);
            city_.Submit(queue_, *frame, renderTick, selection_, figureScale);
        }
        // Robots are placed by Submit, so the camera moves to them after it.
        if (jumpTo_.IsValid()) {
            if (const auto position = city_.DrawnRobotPosition(jumpTo_)) {
                camera_.Focus(*position, kRobotViewDistance);
            }
            jumpTo_ = {};
        }
        if (trainFollowed_) {
            if (const auto position = city_.TrainPosition((*trainFollowed_)[0], (*trainFollowed_)[1], renderTick)) {
                if (trainJump_) {
                    camera_.Focus(*position, kRobotViewDistance * 2.0F);
                } else {
                    camera_.FocusTarget(*position);
                }
            }
            trainJump_ = false;
        }
        if (following_) {
            if (const auto position =
                    city_.DrawnRobotPosition(selection_.robot)) {
                camera_.FocusTarget(*position);
            }
        }
        // The time of day and cloud the city is lit as (--look-at sets them).
        const double dayMinute = dayMinuteOverride_.value_or(
            std::fmod(renderTick, static_cast<double>(sim::kMinutesPerDay)));
        // A rainy --look-at shot pours from its first frame.
        const std::uint32_t rain = overcastOverride_ ? (*overcastOverride_ > 0.0F ? sim::kMaxRain : 0U)
                                                     : frame != nullptr ? frame->rain : 0U;
        if (overcastOverride_ && lookFrames_ == 1) {
            rain_->Settle(rain);
        }
        rain_->Update(
            frameSeconds, rain, camera_.Target(),
            camera_.MakeCamera(width_, height_).GetPos(), camera_.Distance(),
            CityView::DaylightAt(dayMinute));
        rain_->Submit(queue_);
        const float overcast = overcastOverride_.value_or(rain_->Level());
        city_.SyncLights(scene_);
        city_.UpdateLights(
            scene_,
            dayMinute,
            selection_, camera_.Target(), overcast);
        renderer_.SetSky(CityView::SkyAt(
            dayMinute,
            overcast));
        renderer_.SetWetness(rain_->Level());
        renderer_.Render(scene_, queue_, camera_.MakeCamera(width_, height_));
        // The navigation debug lines, seen through everything.
        if (city_.showNavigation && !city_.NavigationLines().empty()) {
            if (!lines_) {
                lines_ = std::make_unique<LabLines>();
            }
            lines_->Draw(camera_.MakeCamera(width_, height_).GetViewProjectionMatrix(), {},
                         city_.NavigationLines());
        }
        overlay_->Render();
    }

    void DrawStatusWindow(const WorldFrame* frame, double renderTick) {
        constexpr float kMargin = 10.0F;
        ImGui::SetNextWindowPos(ImVec2{kMargin, kMargin},
                                ImGuiCond_FirstUseEver);
        if (theme::BeginPanel("City", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            const auto tick = static_cast<sim::Tick>(std::floor(renderTick));
            ImGui::TextUnformatted(sim::FormatTime(tick).c_str());
            if (frame != nullptr && frame->rain > 0) {
                ImGui::SameLine();
                ImGui::TextColored(
                    theme::kInfo, "%s",
                    std::string{sim::RainName(frame->rain)}.c_str());
            }

            bool paused = host_.IsPaused();
            if (ImGui::Checkbox("Paused", &paused)) {
                host_.SetPaused(paused);
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(!paused);
            if (ImGui::Button("Step")) {
                host_.RequestStep();
            }
            ImGui::EndDisabled();

            for (std::size_t index = 0; index < kSpeeds.size(); ++index) {
                if (index > 0) {
                    ImGui::SameLine();
                }
                const std::string label = std::format("x{}", kSpeeds.at(index));
                if (ImGui::RadioButton(label.c_str(),
                                       host_.Speed() == kSpeeds.at(index))) {
                    host_.SetSpeed(kSpeeds.at(index));
                }
            }

            if (frame != nullptr) {
                ImGui::Text("%u resting, %u working, %u out, %u walking",
                            frame->resting, frame->working, frame->visiting,
                            frame->walking);
            }
            ImGui::TextDisabled("%.0f fps", ImGui::GetIO().Framerate);
            if (ImGui::Button("Save")) {
                auto saved = host_.Save(savePath_);
                ShowMessage(
                    saved ? std::format("Saved {}", savePath_.string())
                          : std::format("Save failed: {}", saved.error()));
            }
            ImGui::SameLine();
            if (ImGui::Button("Screenshot")) {
                screenshotRequested_ = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("Statistics")) {
                statistics_.open = !statistics_.open;
            }
            ImGui::Checkbox("Navigation", &city_.showNavigation);
            ImGui::SetItemTooltip("Streets (blue), robots' walks (green, the selected one white), "
                                  "the open floor's ways (yellow) and spots (magenta), stairs (cyan)");
            if (glfwGetTime() < messageUntil_) {
                ImGui::TextDisabled("%s", message_.c_str());
            }
            if (ImGui::CollapsingHeader("Controls")) {
                ImGui::BulletText("Click a building, room or robot to inspect");
                ImGui::BulletText("Q / E: floor down / up");
                ImGui::BulletText("Drag: orbit   Wheel: zoom   WASD: move");
                ImGui::BulletText("Space: pause   N: step   1-5: speed");
                ImGui::BulletText(
                    "Double-click a robot or its name: look at it");
                ImGui::BulletText("F: follow the selected robot");
                ImGui::BulletText("T: statistics");
                ImGui::BulletText("F5: save   F12: screenshot");
                ImGui::BulletText("Esc: close the selection, then quit");
            }
            if (ImGui::CollapsingHeader("Display")) {
                // How the frame's light maps to the screen.
                ToneMapping toneMapping = renderer_.GetToneMapping();
                constexpr std::array<const char*, 3> kOperators{
                    "None (clamp)", "Reinhard", "ACES"};
                int selected = static_cast<int>(toneMapping.op);
                bool changed =
                    ImGui::Combo("Tone mapping", &selected, kOperators.data(),
                                 static_cast<int>(kOperators.size()));
                // Stops of correction on the camera's exposure.
                changed |= ImGui::SliderFloat("Exposure (EV)", &toneMapping.exposure,
                                              -4.0F, 4.0F, "%+.1f");
                if (changed) {
                    toneMapping.op = static_cast<ToneMapOperator>(selected);
                    renderer_.SetToneMapping(toneMapping);
                }
                BloomSettings bloom = renderer_.GetBloom();
                bool bloomChanged = ImGui::SliderFloat("Bloom", &bloom.strength,
                                                       0.0F, 0.5F, "%.3f");
                bloomChanged |= ImGui::SliderFloat(
                    "Bloom threshold", &bloom.threshold, 0.0F, 4.0F, "%.2f");
                bloomChanged |= ImGui::SliderFloat(
                    "Bloom radius", &bloom.radius, 0.5F, 3.0F, "%.2f");
                if (bloomChanged) {
                    renderer_.SetBloom(bloom);
                }
                // The opaque geometry of the last frame.
                const RenderStatistics& statistics = renderer_.GetStatistics();
                ImGui::Text("Meshes: %zu drawn, %zu culled",
                            statistics.meshesDrawn, statistics.meshesCulled);
                ImGui::Text("Batches: %zu drawn (%zu instances), %zu culled",
                            statistics.batchesDrawn,
                            statistics.batchInstancesDrawn,
                            statistics.batchesCulled);
                ImGui::Text("Draw calls: %zu", statistics.drawCalls);
            }
        }
        theme::EndPanel();
    }

    // Sets the lighting and camera for the current --look-at shot; false once
    // every shot is taken.
    bool StepLook() {
        constexpr int kSettleFrames = 30;
        if (lookIndex_ >= looks_.size() * 2) {
            return false;
        }
        const LookAt& look = looks_[lookIndex_ / 2];
        const bool toward = lookIndex_ % 2 == 0;
        dayMinuteOverride_ = look.minuteOfDay;
        overcastOverride_ = look.rain ? 1.0F : 0.0F;
        city_.showNavigation = look.navigation;
        glm::vec3 sun = CityView::TowardSun(look.minuteOfDay);
        sun.y = 0.0F;
        camera_.LookAlong(toward ? sun : -sun);
        if (!lookView_) {
            lookView_ = std::pair{camera_.Distance(), camera_.Pitch()};
            lookTarget_ = camera_.Target();
        }
        constexpr float kCloseDistance = 40.0F * CityView::kUnitsPerMeter;
        constexpr float kClosePitch = 15.0F;
        if (look.inside) {
            if (lookFrames_ == 0) {
                OpenBuilding(HabitatNear(city_, *lookTarget_));
            }
        } else {
            selection_ = {};
            if (lookFrames_ == 0 && lookTarget_) {
                camera_.FocusTarget(*lookTarget_);
            }
            camera_.Focus(camera_.Target(), look.close ? kCloseDistance : lookView_->first);
            camera_.SetPitch(look.close ? kClosePitch : lookView_->second);
        }
        if (++lookFrames_ >= kSettleFrames) {
            lookFrames_ = 0;
            lookShot_ = true;
        }
        return true;
    }

    void SaveLookShot() {
        const LookAt& look = looks_[lookIndex_ / 2];
        const auto minute = static_cast<int>(look.minuteOfDay);
        const std::filesystem::path path =
            std::format("screenshots/look-{:02}{:02}{}{}{}{}-{}.png", minute / 60, minute % 60,
                        look.rain ? "r" : "", look.close ? "c" : "", look.inside ? "i" : "",
                        look.navigation ? "n" : "",
                        lookIndex_ % 2 == 0 ? "toward" : "away");
        if (auto saved = SaveScreenshot(path, width_, height_); !saved) {
            spdlog::error("Screenshot failed: {}", saved.error());
        } else {
            spdlog::info("Saved {}", path.string());
        }
        ++lookIndex_;
    }

    void TakeScreenshot() {
        auto path = TimestampedScreenshotPath("screenshots");
        if (!path) {
            ShowMessage(std::format("Screenshot failed: {}", path.error()));
            return;
        }
        auto saved = SaveScreenshot(*path, width_, height_);
        ShowMessage(saved
                        ? std::format("Screenshot saved: {}", path->string())
                        : std::format("Screenshot failed: {}", saved.error()));
    }

    void ShowMessage(std::string message) {
        spdlog::info("{}", message);
        message_ = std::move(message);
        messageUntil_ = glfwGetTime() + kMessageSeconds;
    }

    static void LogFailure(const std::exception_ptr& failure) {
        try {
            std::rethrow_exception(failure);
        } catch (const std::exception& error) {
            spdlog::critical("Simulation failed: {}", error.what());
        } catch (...) {
            spdlog::critical("Simulation failed with an unknown error");
        }
    }

    GLFWwindow& window_;
    std::filesystem::path savePath_;
    int width_{kWindowWidth};
    int height_{kWindowHeight};
    GameRenderer renderer_;
    Scene scene_;
    RenderQueue queue_;
    SimulationHost host_;
    CityView city_;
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
    // The camera stays on the selected robot.
    bool following_{false};
    // Robot to move the camera to once it has been drawn.
    sim::EntityId jumpTo_;
    // The train the camera follows (line, train), and whether to jump there.
    std::optional<std::array<std::uint32_t, 2>> trainFollowed_;
    bool trainJump_{false};
    bool screenshotRequested_{false};
    // --look-at: the shots to take, the one being set up, and the lighting it
    // overrides.
    std::vector<LookAt> looks_;
    // The camera's distance and pitch before the first shot, for the far ones.
    std::optional<std::pair<float, float>> lookView_;
    std::optional<glm::vec3> lookTarget_;

    std::size_t lookIndex_{};
    int lookFrames_{};
    bool lookShot_{false};
    std::optional<double> dayMinuteOverride_;
    std::optional<float> overcastOverride_;
    Selection selection_;
    StatisticsView statistics_;
    std::uint64_t cityVersion_{};
};

int RunGame(GLFWwindow& window, const Options& options) {
    Game game(window, options, LoadWorldOnScreen(window, options));
    return game.Run();
}

}  // namespace

int main(int argc, char* argv[]) {
    const auto options =
        ParseOptions(std::span(argv, static_cast<std::size_t>(argc)));
    if (!options) {
        return EXIT_FAILURE;
    }
    if (glfwInit() == 0) {
        return EXIT_FAILURE;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(kWindowWidth, kWindowHeight,
                                          "Mechapunk", nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return EXIT_FAILURE;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (gladLoadGL(static_cast<GLADloadfunc>(glfwGetProcAddress)) == 0 ||
        !GLAD_GL_VERSION_4_6) {
        spdlog::critical("OpenGL 4.6 core is required");
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glClearColor(0.0F, 0.0F, 0.0F, 1.0F);

    int result = EXIT_FAILURE;
    try {
        result = RunGame(*window, *options);
    } catch (const std::exception& error) {
        spdlog::critical("Mechapunk failed: {}", error.what());
    }
    // GL resources are released inside RunGame while the context is alive.
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}
