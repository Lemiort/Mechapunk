// Drawing one frame and the City panel: the rendering pass with the rain,
// the lights and the camera, and the status panel with its speed, save and
// "Force rain" test aids.
#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <system_error>

#include "imgui.h"

#include "Game.hpp"
#include "Inspector.hpp"
#include "UiTheme.hpp"
#include "Version.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Weather.hpp"

namespace mechapunk {

void Game::RenderFrame() {
    const auto frame = host_.LatestFrame();
    const double renderTick = host_.RenderTick();

    overlay_->BeginFrame();
    // An open menu stands in the panels' place. REQ-268
    if (pauseMenu_.IsOpen()) {
        DrawMenu();
    } else {
        DrawPanels(frame.get(), renderTick);
    }
    // A selected robot that was scrapped is gone.
    if (frame != nullptr && selection_.robot.IsValid() &&
        SimulationHost::FindRobot(*frame, selection_.robot) == nullptr) {
        selection_.robot = {};
        cameraLocked_ = false;
    }
    if (frame != nullptr && frame->cityVersion != cityVersion_ && frame->city != nullptr) {
        city_.UpdateCity(*frame->city, frame->projects);  // Units opened or closed.
        cityVersion_ = frame->cityVersion;
    }
    cameraLocked_ = cameraLocked_ && CanLockOn(selection_);
    if (cameraLocked_ && frame != nullptr) {
        KeepLockedInView(*frame, renderTick);
    }

    const double now = glfwGetTime();
    const auto frameSeconds = static_cast<float>(now - lastFrameAt_);
    lastFrameAt_ = now;
    queue_.Clear();
    if (frame != nullptr) {
        const float figureScale =
            std::clamp(camera_.Distance() * kFigureScalePerUnit, 1.0F,
                       kMaxFigureScale);
        // REQ-282
        cast_.Begin(frameSeconds, host_.IsPaused(),
                    frame->directory, frame->talks, renderTick);
        // Robots out of this sight are not placed; none is left out when the
        // camera is about to jump. REQ-363
        city_.robotReach.reset();
        if (!jumpTo_.IsValid() && !jumpToCar_ && !cameraLocked_) {
            const Camera seeing = camera_.MakeCamera(width_, height_);
            const double minute = dayMinuteOverride_.value_or(std::fmod(renderTick, static_cast<double>(sim::kMinutesPerDay)));
            city_.robotReach.emplace(seeing.GetViewProjectionMatrix(), CityView::SunWay(minute));
        }
        city_.Submit(queue_, *frame, renderTick, selection_, figureScale,
                     camera_.MakeCamera(width_, height_).GetPos());
    }
    // Robots are placed by Submit, so the camera moves to them after it: once,
    // or with every picture while it is locked on one.
    // REQ-345
    if (jumpTo_.IsValid()) {
        if (const auto position = city_.DrawnRobotPosition(jumpTo_)) {
            camera_.Focus(*position, kRobotViewDistance);
        }
        jumpTo_ = {};
    }
    if (jumpToCar_) {
        if (const auto position = city_.TrainPosition(*jumpToCar_, renderTick)) {
            camera_.Focus(*position, kRobotViewDistance * 2.0F);
        }
        jumpToCar_.reset();
    }
    if (cameraLocked_) {
        const auto car = SelectedCar(selection_);
        if (const auto position = car ? city_.TrainPosition(*car, renderTick)
                                      : city_.DrawnRobotPosition(selection_.robot)) {
            camera_.FocusTarget(*position);
        }
    }
    // The time of day and cloud the city is lit as (--look-at sets them).
    const double dayMinute = dayMinuteOverride_.value_or(
        std::fmod(renderTick, static_cast<double>(sim::kMinutesPerDay)));
    // What moves is left out by the camera of this very picture, so only after
    // the camera has followed it.
    if (frame != nullptr) {
        const Camera camera = camera_.MakeCamera(width_, height_);
        const ShadowReach reach(camera.GetViewProjectionMatrix(), CityView::SunWay(dayMinute));
        city_.SubmitTrains(queue_, reach);
        cast_.Submit(queue_, camera, reach);
    }
    // A rainy --look-at shot pours from its first frame; the status
    // panel's "Force rain" test aid overrides the weather the same way.
    const std::uint32_t rain = rainOverride_.value_or(
        overcastOverride_ ? (*overcastOverride_ > 0.0F ? sim::kMaxRain : 0U)
                          : frame != nullptr ? frame->rain : 0U);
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
    if (frame != nullptr) {
        renderer_.Outline(cast_.Outlined(), city_.Outlined(), camera_.MakeCamera(width_, height_));
    }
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

void Game::DrawPanels(const WorldFrame* frame, double renderTick) {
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
    DrawStatusWindow(frame, renderTick);
    if (frame == nullptr) {
        return;
    }
    if (const auto picked = DrawStatistics(statistics_, *frame, city_)) {
        ApplySelection(picked->selection);
        jumpTo_ = picked->selection.robot;
    }
    host_.Watch(selection_.robot.IsValid() ? selection_.robot : selection_.room);
    host_.WatchBuilding(selection_.building);
    host_.WatchBox(selection_.box);
    if (const auto next = DrawInspector(selection_, *frame, city_,
                                        host_, cameraLocked_);
        next && next->toggleSkip) {
        ToggleSkip();
    } else if (next) {
        ApplySelection(next->selection);
        if (next->jumpToTrain) {
            jumpToCar_ = next->jumpToTrain;
            // A look away from what it is locked on ends the lock.
            cameraLocked_ = cameraLocked_ && SelectedCar(selection_) == jumpToCar_;
        }
        if (next->jumpToStation) {
            cameraLocked_ = false;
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

void Game::DrawStatusWindow(const WorldFrame* frame, double renderTick) {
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
        if (host_.IsSkipping()) {
            ImGui::TextColored(theme::kInfo, "Skipping to the robot's next event (J: stop)");
        }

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

        // A test aid: wet the city without waiting for the weather's
        // next spell. The slider dials the amount from drizzle to
        // downpour; unchecked, the city's weather rules.
        // REQ-206
        bool forceRain = rainOverride_.has_value();
        if (ImGui::Checkbox("Force rain", &forceRain)) {
            rainOverride_ = forceRain ? std::optional<std::uint32_t>{kForceRain}
                                      : std::nullopt;
        }
        if (rainOverride_.has_value()) {
            ImGui::SameLine();
            int amount = static_cast<int>(*rainOverride_);
            if (ImGui::SliderInt("##rain", &amount, 10, 100)) {
                rainOverride_ = static_cast<std::uint32_t>(amount);
            }
            ImGui::SameLine();
            const std::string name{sim::RainName(*rainOverride_)};
            ImGui::TextUnformatted(name.c_str());
        }

        if (frame != nullptr) {
            ImGui::Text("%u resting, %u working, %u out, %u walking",
                        frame->resting, frame->working, frame->visiting,
                        frame->walking);
        }
        ImGui::TextDisabled("%.0f fps", ImGui::GetIO().Framerate);
        const glm::vec3 eye = camera_.Position();
        const glm::vec3 aim = camera_.Target();
        constexpr float metresPerUnit = 1.0F / CityView::kUnitsPerMeter;
        ImGui::TextDisabled(
            "cam %.0f, %.0f, %.0f m looking at %.0f, %.0f, %.0f m",
            eye.x * metresPerUnit, eye.y * metresPerUnit, eye.z * metresPerUnit,
            aim.x * metresPerUnit, aim.y * metresPerUnit,
            aim.z * metresPerUnit);
        ImGui::TextDisabled("%s", kVersionText);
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
                "Double-click a robot, its name or a train: look at it");
            ImGui::BulletText("F: lock the camera on the selected robot or train");
            ImGui::BulletText("J: skip to the selected robot's next event");
            ImGui::BulletText("T: statistics");
            ImGui::BulletText("F5: save   F12: screenshot");
            ImGui::BulletText("Esc: close the selection, then the pause menu");
        }
        if (ImGui::CollapsingHeader("Display")) {
            // The look is set in the pause menu's settings; the header keeps
            // the draw statistics. REQ-265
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

}  // namespace mechapunk
