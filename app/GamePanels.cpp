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
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Weather.hpp"

namespace mechapunk {

void Game::RenderFrame() {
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
    DrawGraphicsSettings();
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
        ImGui::TextDisabled("Mechapunk " MECHAPUNK_RELEASE_VERSION);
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

}  // namespace mechapunk
