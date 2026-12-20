#pragma once

#include <imgui.h>

// The look of the game's panels: a cyberpunk HUD (cut corners, a header
// strip with a tag, brackets, scanlines, segmented bars, marked section
// headers) and the palette the panels colour their text and bars with.
namespace mechapunk::theme {

// Neon accents.
constexpr ImVec4 kRed{1.0F, 0.33F, 0.33F, 1.0F};
constexpr ImVec4 kCyan{0.33F, 0.96F, 1.0F, 1.0F};
constexpr ImVec4 kYellow{0.99F, 0.93F, 0.31F, 1.0F};
constexpr ImVec4 kGreen{0.3F, 1.0F, 0.6F, 1.0F};
constexpr ImVec4 kOrange{1.0F, 0.6F, 0.2F, 1.0F};
constexpr ImVec4 kMagenta{1.0F, 0.2F, 0.6F, 1.0F};

// Roles the panels use.
constexpr ImVec4 kTitle = kYellow;          // names at the top of a page
constexpr ImVec4 kLink = kCyan;             // clickable names
constexpr ImVec4 kGood = kGreen;            // things going well
constexpr ImVec4 kBad = kRed;               // things going badly
constexpr ImVec4 kWarning = kOrange;        // a robot in trouble
constexpr ImVec4 kInfo{0.55F, 0.75F, 1.0F, 1.0F};  // weather and notes

// Loads the UI font and sets the style. Call once, after the ImGui context
// exists and before the first frame.
void Apply();

// Adds the UI face - the first font file that exists - to the current
// context's atlas at `size` pixels, before the first frame; null when no
// font file exists. Apply reads it for the default face; the menu reads it
// for its title's larger face.
ImFont* AddUiFont(float size);

// A themed top-level window, in place of ImGui::Begin/End: call EndPanel
// whatever BeginPanel returns. A close button shows when open is given.
// Unless the window resizes itself, its body scrolls under a fixed header.
bool BeginPanel(const char* title, bool* open = nullptr, ImGuiWindowFlags flags = 0);
void EndPanel();

// A section header, in place of ImGui::SeparatorText.
void Section(const char* label);

// A segmented bar, in place of ImGui::ProgressBar; coloured by
// ImGuiCol_PlotHistogram, so PushStyleColor still tints it.
void Bar(float fraction, ImVec2 size = ImVec2{-1.0F, 0.0F}, const char* overlay = nullptr);

}  // namespace mechapunk::theme
