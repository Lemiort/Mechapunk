#pragma once

// Interior-mapped windows: each pane of a building draws a fake room behind
// its glass (assets/shaders/InteriorWindow.fsh traces the room's box and
// reads its faces from the room atlas, assets/textures/interiors.png). This
// part is plain data the tests can read: which room a pane shows, from what
// stands on its floor, and how the atlas is laid out. The materials that draw
// it are InteriorWindowLook's (GameRenderer.hpp).

#include <cstddef>
#include <cstdint>

#include "mechapunk/sim/City.hpp"

namespace mechapunk {

// The kinds of room a window can show; the atlas has a row of each.
enum class WindowRoom : std::uint8_t { Home, Dorm, Office, Shop, Leisure, Empty };
inline constexpr std::size_t kWindowRooms = 6;

// The room a sim room kind looks like through a window.
[[nodiscard]] WindowRoom WindowRoomOfKind(sim::RoomKind kind, sim::ApartmentClass apartment);

// The room the panes of a building's floor show: the kind most of the rooms on
// that floor are (the first in WindowRoom's order on a tie), Empty when no room
// stands there.
[[nodiscard]] WindowRoom WindowRoomOf(const sim::Building& building, std::uint32_t floor);

// The atlas: a row of cells per room type (Home at the top), a column per
// variant, each cell four faces wide and two high - the back wall, the left
// wall, the right wall and the corner glazing, then the floor, the ceiling and
// the furniture (with transparency, standing at kFurnitureDepth of the room's
// depth) and a spare face. The left and right walls and the glazing run from
// the window (u = 0) to the back (u = 1); the floor and ceiling from the
// window (v = 0) to the back (v = 1), as seen from outside. The corner glazing
// is the next wall's glass seen from inside, where a hall behind panorama
// glass meets an outside corner: alpha 1 for what stands indoors (mullions,
// slab edges, blinds), 0 for clear glass the real city shows through.
inline constexpr std::size_t kFacesAcross = 4;
inline constexpr std::size_t kRoomVariants = 8;
inline constexpr std::size_t kFaceTexels = 128;
inline constexpr float kFurnitureDepth = 0.55F;

// Panes stand on whole centimetres, where the processor and the graphics card
// may round to different sides when a pane's place rolls its dice: this moves
// the steps off them (InteriorWindow.fsh's kDiceNudge).
inline constexpr float kDiceNudge = 0.0137F;

// A room behind a pane, in meters: how deep it runs, its least width (a narrow
// window looks into a room wider than itself) and how high a window's sill
// stands over its floor. Behind panorama glass a hall runs on from pane to
// pane, with no side walls, in bays as wide as the least width.
inline constexpr float kRoomDepthMeters = 4.0F;
inline constexpr float kRoomWidthMeters = 3.5F;
inline constexpr float kSillMeters = 0.9F;

}  // namespace mechapunk
