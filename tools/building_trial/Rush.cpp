// REQ-363
// The rush hour (Stage.hpp): the four views of a save with its clock running,
// each picture's time split into placing the robots, handing them on and
// drawing, and the same without robots, without shadows and without
// reflections. "rush" lines are what scripts/speed_check.py reads.

#include "Stage.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <print>
#include <vector>

#include "GraphicsSettings.hpp"

namespace mechapunk::trial {
namespace {

using Clock = std::chrono::steady_clock;
constexpr int kWarmup = 10;
constexpr int kTimed = 60;
// The game's own pace at speed 1: a game minute a second, 60 pictures of it.
constexpr double kMinutesAPicture = 1.0 / 60.0;

struct Split {
    std::vector<double> whole;
    std::vector<double> place;
    std::vector<double> hand;
    std::vector<double> draw;
    std::vector<double> card;
};

double Median(std::vector<double>& values) {
    std::ranges::sort(values);
    return values[values.size() / 2];
}

double Since(Clock::time_point from, Clock::time_point to) {
    return std::chrono::duration<double, std::milli>(to - from).count();
}

Split Time(Stage& stage, const ViewPoint& view, const WorldFrame& frame, double start, bool robots) {
    Split split;
    std::array<GLuint, 2> stamps{};
    glGenQueries(2, stamps.data());
    for (int picture = 0; picture < kWarmup + kTimed; ++picture) {
        const double tick = start + (picture * kMinutesAPicture);
        const double minute = std::fmod(tick, 1440.0);
        glFinish();
        glQueryCounter(stamps[0], GL_TIMESTAMP);
        const auto begun = Clock::now();
        stage.queue_.Clear();
        stage.cast_->Begin(1.0F / 60.0F, true, frame.directory);
        const ShadowReach reach(view.camera.GetViewProjectionMatrix(), CityView::SunWay(minute));
        stage.city_->robotReach = reach;
        stage.city_->Submit(stage.queue_, frame, tick, {}, 1.0F, view.camera.GetPos());
        stage.city_->SubmitTrains(stage.queue_, reach);
        const auto placed = Clock::now();
        if (robots) {
            stage.cast_->Submit(stage.queue_, view.camera, reach);
        }
        const auto handed = Clock::now();
        stage.Light(minute, view.focus);
        stage.SubmitBuildings(Draw::Levels, view.camera);
        if (stage.tweak_) {
            stage.tweak_(stage.scene_);
        }
        stage.renderer_->Render(stage.scene_, stage.queue_, view.camera);
        stage.renderer_->Outline({}, stage.city_->Outlined(), view.camera);
        const auto issued = Clock::now();
        glQueryCounter(stamps[1], GL_TIMESTAMP);
        glFinish();
        const auto finished = Clock::now();
        std::array<GLuint64, 2> times{};
        glGetQueryObjectui64v(stamps[0], GL_QUERY_RESULT, &times[0]);
        glGetQueryObjectui64v(stamps[1], GL_QUERY_RESULT, &times[1]);
        if (picture >= kWarmup) {
            split.whole.push_back(Since(begun, finished));
            split.place.push_back(Since(begun, placed));
            split.hand.push_back(Since(placed, handed));
            split.draw.push_back(Since(handed, issued));
            split.card.push_back(static_cast<double>(times[1] - times[0]) / 1.0e6);
        }
    }
    glDeleteQueries(2, stamps.data());
    return split;
}

}  // namespace

void MeasureRush(Stage& stage, const RenderSettings& settings) {
    const double start = stage.host_->RenderTick();
    // The same city with nobody under way.
    auto still = std::make_unique<WorldFrame>(*stage.frame_);
    std::size_t walking = 0;
    for (RobotFrame& robot : still->robots) {
        if (robot.activity == sim::RobotActivity::Walking) {
            ++walking;
            robot.activity = sim::RobotActivity::Resting;
        }
    }
    std::println("{} robots, {} walking, minute {:.0f} of the day", still->robots.size(), walking, std::fmod(start, 1440.0));
    struct Case {
        const char* name;
        bool walkers;
        bool handed;
        bool shadows;
        bool reflections;
    };
    const std::vector<ViewPoint> views = stage.Views();
    // A round first: the first pictures after a start take far longer.
    for (const ViewPoint& view : views) {
        Time(stage, view, *stage.frame_, start, true);
    }
    for (const Case& one : {Case{"rush", true, true, true, true}, Case{"no-walkers", false, true, true, true},
                            Case{"not-handed", true, false, true, true}, Case{"no-shadows", true, true, false, true},
                            Case{"no-reflections", true, true, true, false}}) {
        for (DirectionalLight& light : stage.scene_.GetDirectionalLights()) {
            light.SetShadowsEnabled(true);
        }
        RenderSettings changed = settings;
        changed.reflections.enabled = one.reflections;
        stage.renderer_->SetRenderSettings(changed);
        stage.tweak_ = one.shadows ? std::function<void(Scene&)>{} : [](Scene& scene) {
            for (DirectionalLight& light : scene.GetDirectionalLights()) {
                light.SetShadowsEnabled(false);
            }
        };
        for (const ViewPoint& view : views) {
            Split split = Time(stage, view, one.walkers ? *stage.frame_ : *still, start, one.handed);
            std::println("{:>16} {:>8}: {:6.1f} ms (placing {:5.1f}, handing on {:5.1f}, drawing {:5.1f}, graphics card {:5.1f})",
                         one.name, view.name, Median(split.whole), Median(split.place), Median(split.hand), Median(split.draw),
                         Median(split.card));
            std::fflush(stdout);
        }
    }
    stage.tweak_ = nullptr;
    for (DirectionalLight& light : stage.scene_.GetDirectionalLights()) {
        light.SetShadowsEnabled(true);
    }
    stage.renderer_->SetRenderSettings(settings);
}

}  // namespace mechapunk::trial
