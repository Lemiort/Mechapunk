#pragma once

// REQ-288
// The simple form of a building, drawn far away
// (specs/005-building-lod/data-model.md "SimpleForm"): its walls as rectangles
// with facade tiles, a roof on every block, and as boxes what stands on the
// roofs, hangs on the walls or glows. Made from the plan and the pieces of the
// full building. Plain data; lengths in metres, centred on the lot.

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "FacadeKinds.hpp"
#include "FacadeTiles.hpp"
#include "KitLook.hpp"
#include "WindowMap.hpp"

namespace mechapunk {

struct SimpleWall {
    FacadeWall wall;
    std::uint32_t facade{};  // Which of Facades::walls it is.
    std::uint32_t tile{};    // Its place in the catalogue.
    std::uint32_t firstCell{};  // Of SimpleForm::windows; row by row, from the lower left.
};

struct SimpleForm {
    std::vector<SimpleWall> walls;
    std::vector<KitDraw> boxes;       // Roofs, parapets, roof gear, walkways.
    std::vector<KitDraw> lights;      // Neon, signs, beacons.
    std::vector<KitDraw> loosePanes;  // Glass without a tile, with its room.
    std::vector<WindowCell> windows;  // Of all walls (LightWindows).
};

// Whether the simple form draws the piece by itself, so that no tile shows it.
[[nodiscard]] bool HasOwnBox(const KitParams& params, std::span<const Mass> masses, const KitPiece& piece);

// Nothing when a wall has no tile: the building then stays at the medium level.
[[nodiscard]] std::optional<SimpleForm> MakeSimpleForm(const KitParams& params, std::span<const KitPiece> pieces,
                                                       const Facades& facades, const TileCatalogue& tiles,
                                                       const KitMeshes& meshes);

// Where a building stands in the world.
struct Placement {
    glm::vec3 center{0.0F};  // Of its lot on the ground, in world units.
    std::uint8_t facing{};   // Quarter turns about +y.
    float unitsPerMeter{1.0F};
    // A direction of the lot, in the world.
    [[nodiscard]] glm::vec3 Turned(glm::vec3 direction) const;
    // A place on the lot in metres, in the world.
    [[nodiscard]] glm::vec3 ToWorld(glm::vec3 meters) const { return center + (Turned(meters) * unitsPerMeter); }
};

// Fills SimpleForm::windows: the panes WindowLit lights, and the light and room
// InteriorWindow.fsh gives each pane by its place in the world.
void LightWindows(SimpleForm& form, const KitParams& params, std::span<const KitPiece> pieces, const Facades& facades,
                  const Placement& placement, float litShare = kKitLitShare);

}  // namespace mechapunk
