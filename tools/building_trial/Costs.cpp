// REQ-286
// What a picture's time is spent on: the same view again and again, each time
// with one part of the work left out.

#include <cstdio>
#include <functional>
#include <print>
#include <vector>

#include "GraphicsSettings.hpp"
#include "Stage.hpp"

namespace mechapunk::trial {

void MeasureCosts(Stage& stage, const RenderSettings& settings) {
    struct Case {
        const char* name;
        std::function<void(Scene&)> scene{};
        std::function<void(RenderSettings&)> settings{};
        Leave leave{};
        int divide{1};
    };
    const std::vector<Case> cases{
        {.name = "everything"},
        {.name = "no sun shadows", .scene = [](Scene& scene) { for (DirectionalLight& light : scene.GetDirectionalLights()) { light.SetShadowsEnabled(false); } }},
        {.name = "no lamps", .scene = [](Scene& scene) {
             for (PointLight& light : scene.GetPointLights()) { light.SetIntensity(LuminousIntensity{0.0F}); }
             for (SpotLight& light : scene.GetSpotLights()) { light.SetIntensity(LuminousIntensity{0.0F}); }
         }},
        {.name = "no reflections", .settings = [](RenderSettings& with) { with.reflections.enabled = false; }},
        {.name = "shadow maps of 2048", .settings = [](RenderSettings& with) { with.shadows.resolution = 2048; }},
        {.name = "a quarter of the pixels", .divide = 2},
        {.name = "no simple buildings", .leave = {.simple = true}},
        {.name = "no medium buildings", .leave = {.medium = true}},
        {.name = "no full buildings", .leave = {.full = true}},
        {.name = "no buildings", .leave = {.full = true, .medium = true, .simple = true}},
        {.name = "only buildings", .leave = {.rest = true}},
        {.name = "only robots", .leave = {.full = true, .medium = true, .simple = true, .city = true}},
        {.name = "no robots", .leave = {.robots = true}},
        {.name = "robots, no shadows", .scene = [](Scene& scene) { for (DirectionalLight& light : scene.GetDirectionalLights()) { light.SetShadowsEnabled(false); } }, .leave = {.full = true, .medium = true, .simple = true, .city = true}},
        {.name = "neither robots nor buildings", .leave = {.full = true, .medium = true, .simple = true, .robots = true}},
        {.name = "nothing", .leave = {.full = true, .medium = true, .simple = true, .rest = true}},
    };
    std::vector<bool> casting;
    for (const DirectionalLight& light : stage.scene_.GetDirectionalLights()) {
        casting.push_back(light.AreShadowsEnabled());
    }
    const auto restore = [&] {
        std::size_t index = 0;
        for (DirectionalLight& light : stage.scene_.GetDirectionalLights()) {
            light.SetShadowsEnabled(casting[index++]);
        }
    };
    for (const Case& one : cases) {
        RenderSettings with = settings;
        if (one.settings) {
            one.settings(with);
        }
        stage.renderer_->SetRenderSettings(with);
        stage.renderer_->Resize(kWidth / one.divide, kHeight / one.divide);
        restore();
        stage.tweak_ = one.scene;
        stage.leave_ = one.leave;
        for (const ViewPoint& view : stage.Views(one.divide)) {
            const Times times = stage.Measure(Draw::Levels, view, kNoon);
            std::println("{:>24} {:>8}: {:6.1f} ms (processor {:6.1f}, graphics card {:6.1f})", one.name, view.name,
                         times.whole, times.processor, times.graphics);
        }
        std::fflush(stdout);
    }
    restore();
    stage.tweak_ = nullptr;
    stage.leave_ = {};
    stage.renderer_->SetRenderSettings(settings);
    stage.renderer_->Resize(kWidth, kHeight);
}

}  // namespace mechapunk::trial
