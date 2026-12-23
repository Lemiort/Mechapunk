// The settings screen's body: the four exposed groups - screen-space
// reflections, shadows, bloom and tone mapping - editing the draft within the
// clamps' bounds, each control showing its value, and the footer with Save,
// Cancel and Reset to defaults. The host owns the window around it, previews
// the draft when it has a renderer and closes the screen on Save or Cancel.
// Thickness and the roughness band stay hidden at their tuned defaults, and
// the point-light resolution follows the combo as a quarter of it - one
// control, not two. The labels are unique within the body, so the guide's
// repeated-label ## suffixes do not apply here.
// REQ-265 REQ-267

#include "GraphicsSettings.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>

#include "UiTheme.hpp"

namespace mechapunk {
namespace {

// Ctrl+click turns a slider into a text box, whose value ImGui lets out of
// the range unless told to clamp it.
constexpr ImGuiSliderFlags kClamped = ImGuiSliderFlags_AlwaysClamp;

}  // namespace

SettingsScreenResult GraphicsSettings::DrawBody() {
    // Screen-space reflections: the march over the G-buffer.
    theme::Section("Screen-space reflections");
    bool changed = ImGui::Checkbox("Enabled", &draft_.reflections.enabled);
    changed |= ImGui::SliderFloat("Reach (m)", &draft_.reflections.maxDistance,
                                  10.0F, 5000.0F, "%.0f", kClamped);
    changed |= ImGui::SliderFloat("Step size (px)",
                                  &draft_.reflections.stepScale, 1.0F, 32.0F,
                                  "%.0f", kClamped);
    changed |= ImGui::SliderInt("Step count", &draft_.reflections.maxSteps, 8,
                                128, "%d", kClamped);
    ImGui::TextDisabled("Steps are pixels; the march stops at 128, so at "
                        "very high window");
    ImGui::TextDisabled("resolutions the rays cover less - raise the step "
                        "size or step count.");
    // Shadows: one resolution control; the point-light cube faces follow
    // as a quarter of it, so there is no second slider.
    theme::Section("Shadows");
    constexpr std::array<int, 4> kShadowResolutions{512, 1024, 2048, 4096};
    constexpr std::array<const char*, 4> kShadowLabels{"512", "1024", "2048",
                                                       "4096"};
    const int snapped = ClampShadowResolution(draft_.shadows.resolution);
    int selected = static_cast<int>(
        std::find(kShadowResolutions.begin(), kShadowResolutions.end(),
                  snapped) -
        kShadowResolutions.begin());
    if (ImGui::Combo("Resolution", &selected, kShadowLabels.data(),
                     static_cast<int>(kShadowLabels.size()))) {
        draft_.shadows.resolution = kShadowResolutions[selected];
        draft_.shadows.pointResolution = draft_.shadows.resolution / 4;
        changed = true;
    }
    // Bloom: the glow around the bright parts of the frame.
    theme::Section("Bloom");
    changed |= ImGui::SliderFloat("Strength", &draft_.bloom.strength, 0.0F,
                                  0.5F, "%.3f", kClamped);
    changed |= ImGui::SliderFloat("Threshold", &draft_.bloom.threshold, 0.0F,
                                  4.0F, "%.2f", kClamped);
    changed |= ImGui::SliderFloat("Radius", &draft_.bloom.radius, 0.5F, 3.0F,
                                  "%.2f", kClamped);
    // Tone mapping: how the frame's light becomes screen colours.
    theme::Section("Tone mapping");
    constexpr std::array<const char*, 3> kOperators{"None (clamp)", "Reinhard",
                                                    "ACES"};
    int op = static_cast<int>(draft_.toneMapping.op);
    if (ImGui::Combo("Operator", &op, kOperators.data(),
                     static_cast<int>(kOperators.size()))) {
        draft_.toneMapping.op = static_cast<ToneMapOperator>(op);
        changed = true;
    }
    changed |= ImGui::SliderFloat("Exposure (EV)",
                                  &draft_.toneMapping.exposure, -4.0F, 4.0F,
                                  "%+.1f", kClamped);

    // The footer. The reset is one more edit of the draft: Cancel undoes it
    // and only Save stores it.
    ImGui::Spacing();
    SettingsAction action = SettingsAction::None;
    if (ImGui::Button("Save")) {
        // A failed write is logged by the engine, and the values stay in
        // effect for the session either way.
        (void)Save();
        action = SettingsAction::Save;
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) {
        Cancel();
        action = SettingsAction::Cancel;
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset to defaults")) {
        Reset();
        changed = true;
    }
    return {.changed = changed, .action = action};
}

}  // namespace mechapunk
