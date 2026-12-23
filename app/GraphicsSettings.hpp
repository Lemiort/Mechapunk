#pragma once

// The graphics settings menu (tasks G1-G3, specs/001-graphics-settings-menu):
// the player's render preferences - reflections, shadows, bloom and tone
// mapping - as one value the menu edits, the game applies and the user data
// directory stores. The pure parts are header-inline so any test can read
// them; the window's ImGui body lives in GraphicsSettings.cpp, which only
// the game executable links. Nothing here reaches the simulation: the
// settings are view-layer only, and the same city plays out identically
// whatever they say.

#include <algorithm>
#include <cstdlib>
#include <functional>

#include "RenderSettings.hpp"
#include "UserData.hpp"

namespace mechapunk {

// The shipped collection: the values the boot set by hand (GameRenderer's
// tone mapping and bloom) and the SSR starting values the mirror-street
// testing settled on - a kilometre of reach, 128 steps at 12-pixel steps,
// the march's thickness tightened to 0.05 for the long reach. The march's
// roughness gate (full 0.45, none 0.75) and the bloom's threshold, soft
// knee and radius stay at the engine's defaults.
// REQ-264
[[nodiscard]] inline RenderSettings GameDefaultRenderSettings() {
    RenderSettings settings;
    settings.shadows.resolution = 4096;
    settings.shadows.pointResolution = 1024;
    settings.reflections.enabled = true;
    settings.reflections.maxSteps = 128;
    settings.reflections.maxDistance = 1000.0F;
    settings.reflections.thickness = 0.05F;
    settings.reflections.stepScale = 12.0F;
    settings.bloom.strength = 0.4F;
    settings.toneMapping.op = ToneMapOperator::Aces;
    settings.toneMapping.exposure = 0.0F;
    return settings;
}

// The bounds of each exposed control. The menu's widgets cannot leave them,
// and a loaded value passes through them once, so a hand-edited or foreign
// settings file cannot install an out-of-range value.
// REQ-264
[[nodiscard]] inline float ClampReach(float meters) {
    return std::clamp(meters, 10.0F, 5000.0F);
}
[[nodiscard]] inline float ClampStepScale(float pixels) {
    return std::clamp(pixels, 1.0F, 32.0F);
}
[[nodiscard]] inline int ClampStepCount(int steps) {
    return std::clamp(steps, 8, 128);
}
[[nodiscard]] inline float ClampBloomStrength(float strength) {
    return std::clamp(strength, 0.0F, 0.5F);
}
[[nodiscard]] inline float ClampBloomThreshold(float threshold) {
    return std::clamp(threshold, 0.0F, 4.0F);
}
[[nodiscard]] inline float ClampBloomRadius(float radius) {
    return std::clamp(radius, 0.5F, 3.0F);
}
[[nodiscard]] inline float ClampExposure(float exposure) {
    return std::clamp(exposure, -4.0F, 4.0F);
}

// The shadow resolution combo's members; a loaded value snaps to the
// nearest one, and the point resolution follows as a quarter of it - the
// menu has one control, so the derived value is the only coherent one.
[[nodiscard]] inline int ClampShadowResolution(int resolution) {
    static constexpr int kChoices[] = {512, 1024, 2048, 4096};
    int best = kChoices[0];
    for (const int choice : kChoices) {
        if (std::abs(choice - resolution) < std::abs(best - resolution)) {
            best = choice;
        }
    }
    return best;
}

// The whole collection clamped: what a loaded value passes through before
// it is applied or stored.
[[nodiscard]] inline RenderSettings ClampRenderSettings(
        RenderSettings settings) {
    settings.shadows.resolution =
        ClampShadowResolution(settings.shadows.resolution);
    settings.shadows.pointResolution = settings.shadows.resolution / 4;
    settings.reflections.maxDistance =
        ClampReach(settings.reflections.maxDistance);
    settings.reflections.stepScale = ClampStepScale(settings.reflections.stepScale);
    settings.reflections.maxSteps = ClampStepCount(settings.reflections.maxSteps);
    settings.bloom.strength = ClampBloomStrength(settings.bloom.strength);
    settings.bloom.threshold = ClampBloomThreshold(settings.bloom.threshold);
    settings.bloom.radius = ClampBloomRadius(settings.bloom.radius);
    settings.toneMapping.exposure = ClampExposure(settings.toneMapping.exposure);
    return settings;
}

// The stored collection: the file's values over the shipped defaults - a
// missing file falls back silently, a malformed one the engine has already
// warned about and the game does not double-log - clamped into the ranges
// above.
// REQ-264
[[nodiscard]] inline RenderSettings LoadGraphicsSettings() {
    const RenderSettings defaults = GameDefaultRenderSettings();
    RenderSettings settings =
        LoadRenderSettings(DefaultRenderSettingsPath(), defaults)
            .value_or(defaults);
    return ClampRenderSettings(settings);
}

// Stores the collection under the user data directory; false when the file
// cannot be written (the engine has logged it; the session keeps running
// with the in-memory value).
// REQ-264
[[nodiscard]] inline bool StoreGraphicsSettings(
        const RenderSettings& settings) {
    return SaveRenderSettings(settings, DefaultRenderSettingsPath());
}

// The menu's state: the current collection, the window that edits it and
// the store every change writes to. The game host constructs it from
// LoadGraphicsSettings() and applies its value to the renderer at start;
// the main menu constructs it the same way but draws it with no apply
// callback - the menu has no renderer, so its changes store only and take
// effect when the game session starts.
// REQ-264 REQ-265
class GraphicsSettings {
public:
    explicit GraphicsSettings(
            RenderSettings settings = GameDefaultRenderSettings())
            : settings_(settings) {}

    // The current collection, for a host to apply once at start.
    [[nodiscard]] const RenderSettings& Settings() const { return settings_; }

    // Replaces the held collection with the shipped one; the window applies
    // and stores it after the click (FR-010), and any test reads the
    // semantics here, the button living in the window's translation unit.
    // REQ-265
    void Reset() { settings_ = GameDefaultRenderSettings(); }

    // Draws the window while `open` is true and clears it when the window
    // closes; `apply` (empty on the main menu) runs after every change
    // with the new collection. Every change stores on its own.
    void Draw(bool& open,
              const std::function<void(const RenderSettings&)>& apply = {});

private:
    RenderSettings settings_;
};

}  // namespace mechapunk