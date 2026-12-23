// The Graphics Settings window (tasks G2, G3): the four exposed groups -
// screen-space reflections, shadows, bloom and tone mapping - editing the
// held RenderSettings within the G1 clamps' bounds, each control showing its
// value. Every change runs the host's apply callback with the new collection
// and stores on its own (contracts/render-settings-file.md): the file is a
// cache of preferences, and a failed write logs engine-side while the
// session keeps running with the in-memory value. The main menu passes no
// callback, as it has no renderer - its changes store only. Thickness and
// the roughness band stay hidden at their tuned defaults, and the point-
// light resolution follows the combo as a quarter of it - one control, not
// two. The footer's "Reset to defaults" restores the shipped collection and
// applies and stores it like any other change. The labels are unique within
// the window, and ImGui scopes item ids per window, so the guide's
// repeated-label ## suffixes do not apply here.
// REQ-264 REQ-265

#include "GraphicsSettings.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>

#include "UiTheme.hpp"

namespace mechapunk {

void GraphicsSettings::Draw(
        bool& open,
        const std::function<void(const RenderSettings&)>& apply) {
    if (theme::BeginPanel("Graphics Settings", &open,
                          ImGuiWindowFlags_AlwaysAutoResize)) {
        // Screen-space reflections: the march over the G-buffer.
        theme::Section("Screen-space reflections");
        bool changed =
                ImGui::Checkbox("Enabled", &settings_.reflections.enabled);
        changed |= ImGui::SliderFloat("Reach (m)",
                                      &settings_.reflections.maxDistance,
                                      10.0F, 5000.0F, "%.0f");
        changed |= ImGui::SliderFloat(
                "Step size (px)", &settings_.reflections.stepScale, 1.0F,
                32.0F, "%.0f");
        changed |= ImGui::SliderInt("Step count", &settings_.reflections.maxSteps,
                                    8, 128);
        ImGui::TextDisabled("Steps are pixels; the march stops at 128, so at "
                            "very high window");
        ImGui::TextDisabled("resolutions the rays cover less - raise the step "
                            "size or step count.");
        // Shadows: one resolution control; the point-light cube faces follow
        // as a quarter of it, so there is no second slider.
        theme::Section("Shadows");
        constexpr std::array<int, 4> kShadowResolutions{512, 1024, 2048, 4096};
        constexpr std::array<const char*, 4> kShadowLabels{
                "512", "1024", "2048", "4096"};
        const int snapped =
                ClampShadowResolution(settings_.shadows.resolution);
        int selected = static_cast<int>(std::find(
                kShadowResolutions.begin(), kShadowResolutions.end(), snapped) -
                kShadowResolutions.begin());
        if (ImGui::Combo("Resolution", &selected, kShadowLabels.data(),
                         static_cast<int>(kShadowLabels.size()))) {
            settings_.shadows.resolution = kShadowResolutions[selected];
            settings_.shadows.pointResolution = settings_.shadows.resolution / 4;
            changed = true;
        }
        // Bloom: the glow around the bright parts of the frame.
        theme::Section("Bloom");
        changed |= ImGui::SliderFloat("Strength", &settings_.bloom.strength,
                                      0.0F, 0.5F, "%.3f");
        changed |= ImGui::SliderFloat("Threshold", &settings_.bloom.threshold,
                                      0.0F, 4.0F, "%.2f");
        changed |= ImGui::SliderFloat("Radius", &settings_.bloom.radius, 0.5F,
                                      3.0F, "%.2f");
        // Tone mapping: how the frame's light becomes screen colours.
        theme::Section("Tone mapping");
        constexpr std::array<const char*, 3> kOperators{
                "None (clamp)", "Reinhard", "ACES"};
        int op = static_cast<int>(settings_.toneMapping.op);
        if (ImGui::Combo("Operator", &op, kOperators.data(),
                         static_cast<int>(kOperators.size()))) {
            settings_.toneMapping.op = static_cast<ToneMapOperator>(op);
            changed = true;
        }
        changed |= ImGui::SliderFloat("Exposure (EV)",
                                      &settings_.toneMapping.exposure, -4.0F,
                                      4.0F, "%+.1f");
        // The footer: reset restores the shipped collection and treats it
        // like any other change - applied and stored (FR-010).
        if (ImGui::Button("Reset to defaults")) {
            Reset();
            if (apply) {
                apply(settings_);
            }
            (void)StoreGraphicsSettings(settings_);
        }
        if (changed) {
            if (apply) {
                apply(settings_);
            }
            // Store-on-change (research R4): the write logs engine-side on
            // failure; the in-memory value stands either way.
            (void)StoreGraphicsSettings(settings_);
        }
    }
    theme::EndPanel();
}

}  // namespace mechapunk