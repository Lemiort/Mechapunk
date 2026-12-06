#pragma once

// The outside of a building (task R, step R2): the boxes of its walls, the
// panes of its facades and the pieces of its roofs, all read off the plates
// of its floors (Plates.hpp), so the outside is the inside's outline. Pure
// geometry in the plan's local meters (+z toward the street, y up from the
// ground), unturned, so tests can check it without a renderer.

#include <cstdint>
#include <vector>

#include "mechapunk/sim/City.hpp"

namespace mechapunk {

// One block of wall, from the floor `firstFloor` up to (not including)
// `endFloor`: a rectangle of a plate that stays the same over those floors.
struct MassBox {
    float x0{};
    float x1{};
    float z0{};
    float z1{};
    std::uint32_t firstFloor{};
    std::uint32_t endFloor{};
};

enum class RoofMaterial : std::uint8_t { Tile, Steel, Concrete, Glass, Window, Beacon, Planter };

// A slab of roof or trim: the middle of its underside at (x, y, z), tilted
// about the x axis or the z axis.
struct RoofPiece {
    float x{};
    float y{};
    float z{};
    float sizeX{};
    float sizeY{};
    float sizeZ{};
    float rollXDegrees{};
    float rollZDegrees{};
    RoofMaterial material{RoofMaterial::Concrete};
};

enum class PaneKind : std::uint8_t {
    Window,   // glass that may be lit at night
    Louvre,   // the steel slats of a plant floor
    Rail,     // the parapet of an open gallery
};

// A pane on a facade: a window, a louvre band or a rail, centred at (x, y, z)
// with its size; `floor` and `index` tell lit windows apart.
struct FacadePane {
    float x{};
    float y{};
    float z{};
    float sizeX{};
    float sizeY{};
    float sizeZ{};
    PaneKind kind{PaneKind::Window};
    std::uint32_t floor{};
    std::uint32_t index{};
};

// The walls of a finished building: one box per rectangle of its plates and
// run of floors it stays the same over. The first box is the core.
[[nodiscard]] std::vector<MassBox> MassingOf(const sim::Building& building);

// The panes of every outside wall of every floor, by the style's facade:
// punched windows, ribbons, curtain glass, slit windows on the core, louvres
// on plant floors, rails on galleries and shop glass at street level.
[[nodiscard]] std::vector<FacadePane> FacadeOf(const sim::Building& building);

// Parapets round every roof, planters on terraces, roof clutter, sawtooth
// lights on a shed, crowns and spires on towers. Placed by a hash of the
// building's id, never by a random draw, so two runs look alike.
[[nodiscard]] std::vector<RoofPiece> RoofOf(const sim::Building& building);

// How high the street sign hangs, in meters: 60% of the height, but never
// above the floors whose street face is whole at the middle, or it would
// float beside a setback.
[[nodiscard]] float SignHeightMeters(const sim::Building& building);

}  // namespace mechapunk
