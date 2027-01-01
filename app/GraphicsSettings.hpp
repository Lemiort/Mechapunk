#pragma once

// The graphics settings (specs/001-graphics-settings-menu and
// specs/002-pause-settings-screens): the player's render preferences -
// reflections, shadows, bloom and tone mapping - as one value the settings
// screen edits, the game applies and the user data directory stores. The
// pure parts are header-inline so any test can read them; the screen's
// ImGui body lives in GraphicsSettings.cpp, which only
// the game executable links. Nothing here reaches the simulation: the
// settings are view-layer only, and the same city plays out identically
// whatever they say.

#include <algorithm>
#include <cstdlib>

#include "Finish.hpp"
#include "RenderSettings.hpp"
#include "UserData.hpp"

namespace mechapunk {

// The shipped collection: the values the boot set by hand (GameRenderer's
// tone mapping and bloom) and the SSR starting values the mirror-street
// testing settled on - a kilometre of reach, 128 steps at 12-pixel steps,
// the march's thickness tightened to 0.05 for the long reach. The march's
// roughness gate keeps the mirrors to glass and polished metal (Finish.hpp);
// the bloom's threshold, soft knee and radius stay at the engine's defaults.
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
    settings.reflections.roughnessStart = kMirrorWhole;
    settings.reflections.roughnessEnd = kMirrorNone;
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
    // No control of its own, but files stored before hold an older one.
    settings.reflections.roughnessStart = kMirrorWhole;
    settings.reflections.roughnessEnd = kMirrorNone;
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

// The screen's width where it is hosted: enough for its explanatory lines.
// REQ-267
constexpr float kSettingsWidth = 600.0F;

// What the settings screen's body reports for one frame: whether a control
// or the reset changed the draft, and the footer button that ended the
// screen, if any.
// REQ-267
enum class SettingsAction { None, Save, Cancel };

struct SettingsScreenResult {
    bool changed{false};
    SettingsAction action{SettingsAction::None};
};

// The settings of one run: the committed collection, in effect everywhere
// outside the settings screen, and the draft the screen edits. main makes the
// one instance from LoadGraphicsSettings() and lends it to the menu and the
// game, so a value whose write failed still holds for the session.
// REQ-265 REQ-267
class GraphicsSettings {
public:
    explicit GraphicsSettings(
            RenderSettings settings = GameDefaultRenderSettings())
            : committed_(settings), draft_(settings) {}

    [[nodiscard]] const RenderSettings& Committed() const { return committed_; }
    [[nodiscard]] const RenderSettings& Draft() const { return draft_; }
    [[nodiscard]] RenderSettings& Draft() { return draft_; }

    // Starts an edit from what is in effect: call it when the screen opens.
    void Open() { draft_ = committed_; }

    // Drops the edit; a host that previewed the draft applies Committed().
    void Cancel() { draft_ = committed_; }

    // Puts the shipped collection into the draft, stored only on Save.
    void Reset() { draft_ = GameDefaultRenderSettings(); }

    // Commits the draft, clamped, and stores it; false when the file cannot
    // be written - the engine has logged it and the values stay in effect.
    bool Save() {
        draft_ = ClampRenderSettings(draft_);
        committed_ = draft_;
        return StoreGraphicsSettings(committed_);
    }

    // Draws the screen's controls and its footer into the current ImGui
    // window. Save and Cancel have run when the result names them; the host
    // closes the screen and, in the game, applies the look.
    [[nodiscard]] SettingsScreenResult DrawBody();

private:
    RenderSettings committed_;
    RenderSettings draft_;
};

}  // namespace mechapunk