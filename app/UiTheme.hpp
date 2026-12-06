#pragma once

#include <imgui.h>

// The look of the game's panels: a dark, sharp-edged neon theme to match the
// city at night, and the palette the panels colour their text and bars with.
namespace mechapunk::theme {

// Neon accents.
constexpr ImVec4 kCyan{0.0F, 0.94F, 1.0F, 1.0F};
constexpr ImVec4 kMagenta{1.0F, 0.16F, 0.6F, 1.0F};
constexpr ImVec4 kYellow{0.98F, 0.92F, 0.1F, 1.0F};
constexpr ImVec4 kGreen{0.22F, 1.0F, 0.55F, 1.0F};
constexpr ImVec4 kRed{1.0F, 0.24F, 0.3F, 1.0F};
constexpr ImVec4 kOrange{1.0F, 0.55F, 0.15F, 1.0F};

// Roles the panels use.
constexpr ImVec4 kTitle = kYellow;          // section titles
constexpr ImVec4 kLink = kCyan;             // clickable names
constexpr ImVec4 kGood = kGreen;            // things going well
constexpr ImVec4 kBad = kRed;               // things going badly
constexpr ImVec4 kWarning = kOrange;        // a robot in trouble
constexpr ImVec4 kInfo{0.55F, 0.75F, 1.0F, 1.0F};  // weather and notes

// Loads the UI font and sets the neon style. Call once, after the ImGui
// context exists and before the first frame.
void Apply();

}  // namespace mechapunk::theme
