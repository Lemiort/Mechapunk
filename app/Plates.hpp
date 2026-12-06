#pragma once

// A floor plate (sim/BuildingForm.hpp) as geometry, in the plan's local
// meters (x along the street, +z toward it, y = 0 on the floor): the
// rectangles it covers and the outside walls round them, with the windows of
// each wall. The outside (Massing.cpp, the facades) and the inside
// (Interior*.cpp) both build from these, so a window seen from the street is
// a window in a room.

#include <cstdint>
#include <vector>

#include "mechapunk/sim/BuildingForm.hpp"

namespace mechapunk {

inline constexpr float kBayMeters = 3.5F;
// From the corridor's middle to its walls, and to the outside wall of a
// home, its far face.
inline constexpr float kCorridorHalfMeters = 1.2F;
inline constexpr float kPlateHalfDepth = 11.0F;
// The outside face of a corridor wall on a side with no homes.
inline constexpr float kGalleryFace = 1.35F;
inline constexpr float kCoreWidthMeters = 5.0F;
// A slim core (twin towers) reaches from here to there in z.
inline constexpr float kSlimCoreBack = -5.5F;
inline constexpr float kSlimCoreFront = 8.9F;

enum class RectKind : std::uint8_t { Core, Front, Back, Corridor };

struct PlateRect {
    float x0{};
    float x1{};
    float z0{};
    float z1{};
    RectKind kind{RectKind::Core};
    std::uint32_t arm{};  // 0 east, 1 west; the core's is 0.

    bool operator==(const PlateRect&) const = default;
};

// The core's west and east edges in x.
[[nodiscard]] float CoreWest(sim::CorePlace core);
[[nodiscard]] float CoreEast(sim::CorePlace core);
// The x of the middle of the core: stairs, lifts and the lobby door are
// placed from it.
[[nodiscard]] float CoreMiddle(sim::CorePlace core);

// Where an arm's bays start (at the core) and which way they run (+1 east,
// -1 west).
[[nodiscard]] float ArmStart(sim::CorePlace core, std::uint32_t arm);
[[nodiscard]] float ArmDirection(std::uint32_t arm);

// The rectangles of a floor: the core, and per arm its front and back homes
// and the corridor between them (the corridor alone where a side has fewer
// bays than the other).
[[nodiscard]] std::vector<PlateRect> RectsOf(const sim::FloorPlate& plate, sim::CorePlace core);

// One stretch of outside wall: from (x0, z0) to (x1, z1), straight along x
// or z, and the way out of the building (+-1 in x or z).
struct OutsideWall {
    float x0{};
    float z0{};
    float x1{};
    float z1{};
    float outX{};
    float outZ{};
    // Whether it bounds the core (its windows light the stairs) or a
    // corridor with no homes on that side (an open gallery).
    bool core{false};
    bool gallery{false};
};

// The outside walls of a floor: the outline of its rectangles, each wall the
// longest straight stretch along one side.
[[nodiscard]] std::vector<OutsideWall> OutlineOf(const sim::FloorPlate& plate,
                                                 sim::CorePlace core);

// The middles of the windows along a wall, in meters along it from (x0, z0):
// one in the middle of each bay of a wall along x (bays are counted from the
// core, so they line up with the homes behind), and evenly every 3.5 m along
// a wall along z.
[[nodiscard]] std::vector<float> WindowsAlong(const OutsideWall& wall, sim::CorePlace core);

}  // namespace mechapunk
