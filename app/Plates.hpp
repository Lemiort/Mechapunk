#pragma once

// The shape of every floor of a building (task R, step S5c moved it here
// from the simulation, whose rooms now come off the architect's plan), and
// its geometry, in the plan's local meters (x along the street, +z toward
// it, y = 0 on the floor): the rectangles a plate covers and the outside
// walls round them, with the windows of each wall. The outside (Massing.cpp,
// the facades) and the inside (Interior*.cpp) both build from these, so a
// window seen from the street is a window in a room.

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Ids.hpp"

namespace mechapunk {

// Lengths, in the view's local meters: the footprint is 26 m along the street
// (x) by 22 m deep (z, +z toward the street). A corridor 2.4 m wide runs along
// x through the middle (z = 0) from a core of stairs and lifts, a 5 m strip
// across the whole depth, at the west end or in the middle. Homes and offices
// line the corridor in bays of 3.5 m along x, 9.8 m deep, on its front (+z)
// side, its back side or both: a side of no bays leaves the corridor on the
// outside wall. A west core has one arm of up to 6 bays to the east; a middle
// core two arms of up to 3 bays, east and west.

enum class CorePlace : std::uint8_t { West, Middle };

// Sides of a floor, in the order of FloorPlate::bays.
inline constexpr std::size_t kEastFront = 0;
inline constexpr std::size_t kEastBack = 1;
inline constexpr std::size_t kWestFront = 2;
inline constexpr std::size_t kWestBack = 3;
inline constexpr std::size_t kPlateSides = 4;

struct FloorPlate {
    // Bays along each side of the corridor: [east front, east back, west
    // front, west back]. A west core has only the east arm.
    std::array<std::uint8_t, kPlateSides> bays{};
    // A floor of machines: plant, tanks and louvres, no rooms.
    bool plant{false};
    // The core pulled in from both faces (twin towers above their podium).
    bool slimCore{false};

    bool operator==(const FloorPlate&) const = default;
};

[[nodiscard]] CorePlace CoreOf(sim::BuildingStyle style) noexcept;

// The longest an arm off that core can be, in bays: 6 or 3.
[[nodiscard]] std::uint32_t MaxArmBays(CorePlace core) noexcept;

// Floor `floor` of a building of `kind` and `style` that is `floors` floors
// high when finished (a site passes the height it will reach). The ground
// floor is always whole, for the lobby and the stores. A workplace's arm has
// both sides the same length or one side empty, so a workspace is a
// rectangle.
[[nodiscard]] FloorPlate PlateOf(sim::BuildingKind kind, sim::BuildingStyle style, sim::EntityId id,
                                 std::uint32_t floors, std::uint32_t floor) noexcept;

// The same for a finished building, at its saved height.
[[nodiscard]] FloorPlate PlateOf(const sim::Building& building, std::uint32_t floor) noexcept;

// Bays of arm 0 (east) or 1 (west): the longer of its two sides.
[[nodiscard]] std::uint32_t ArmBays(const FloorPlate& plate, std::uint32_t arm) noexcept;

// Bays one home of a class takes along the corridor: a dorm room 1, a studio
// 2, a one-bedroom flat 3, a two-bedroom flat 6; a penthouse is the whole
// floor (0 here).
[[nodiscard]] std::uint32_t BaysOf(sim::ApartmentClass kind) noexcept;

// Homes of a class the floor holds: whole homes on each side, none of a class
// that fits no side; one penthouse on a floor of 4 bays or more. None on a
// plant floor.
[[nodiscard]] std::uint32_t HomesOn(const FloorPlate& plate, sim::ApartmentClass kind) noexcept;

// `wanted`, or the largest smaller class the floor holds at least one of
// (a dorm room when it holds none at all).
[[nodiscard]] sim::ApartmentClass FitClass(const FloorPlate& plate,
                                           sim::ApartmentClass wanted) noexcept;

// Workspaces a floor holds: two in an arm of 5 bays or more, one in a
// shorter arm. A wing is an arm with any bays: an office tower's workspace
// takes a whole wing.
[[nodiscard]] std::uint32_t WorkspacesOn(const FloorPlate& plate) noexcept;
[[nodiscard]] std::uint32_t WingsOn(const FloorPlate& plate) noexcept;

// Stores side by side on a ground floor: two for every three bays of arm.
[[nodiscard]] std::uint32_t StoresOn(const FloorPlate& plate) noexcept;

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
[[nodiscard]] float CoreWest(CorePlace core);
[[nodiscard]] float CoreEast(CorePlace core);
// The x of the middle of the core: stairs, lifts and the lobby door are
// placed from it.
[[nodiscard]] float CoreMiddle(CorePlace core);

// Where an arm's bays start (at the core) and which way they run (+1 east,
// -1 west).
[[nodiscard]] float ArmStart(CorePlace core, std::uint32_t arm);
[[nodiscard]] float ArmDirection(std::uint32_t arm);

// The rectangles of a floor: the core, and per arm its front and back homes
// and the corridor between them (the corridor alone where a side has fewer
// bays than the other).
[[nodiscard]] std::vector<PlateRect> RectsOf(const FloorPlate& plate, CorePlace core);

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
[[nodiscard]] std::vector<OutsideWall> OutlineOf(const FloorPlate& plate, CorePlace core);

// The middles of the windows along a wall, in meters along it from (x0, z0):
// one in the middle of each bay of a wall along x (bays are counted from the
// core, so they line up with the homes behind), and evenly every 3.5 m along
// a wall along z.
[[nodiscard]] std::vector<float> WindowsAlong(const OutsideWall& wall, CorePlace core);

}  // namespace mechapunk