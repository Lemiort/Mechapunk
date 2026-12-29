#pragma once

// REQ-315
// The metro below the central square as the view draws it: where the ground is
// open for ramps and stairs, the walls round the track, the station box, and the
// pavements robots keep to in blocks that are dug up. Plain data and functions,
// so tests read them without a graphics card. Rectangles are in meters, x east
// and z south; pieces and walks in world units.

#include <optional>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "MetroDraws.hpp"
#include "WalkPoint.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk {

struct GroundRect {
    float x0{}, z0{}, x1{}, z1{};
    [[nodiscard]] bool Holds(float x, float z) const { return x > x0 && x < x1 && z > z0 && z < z1; }
    [[nodiscard]] float Area() const { return (x1 - x0) * (z1 - z0); }
};

// A stretch along a street, in meters on the axis it runs on.
struct Stretch {
    float from{};
    float to{};
};

// A block whose street has a ramp or stairs in it, between two crossings.
struct DugBlock {
    bool alongX{};
    float line{};  // The middle of the street, on the other axis.
    float from{};  // The two crossings' middles.
    float to{};
};

struct Underground {
    std::vector<GroundRect> cuts;     // Always open: ramps and stairs.
    std::vector<GroundRect> station;  // Open while the station is looked into; apart from the cuts.
    std::vector<DugBlock> blocks;
    [[nodiscard]] bool Empty() const { return cuts.empty() && station.empty(); }
};

// Track stands clear of the street from here up, and is covered from here down.
inline constexpr float kClearDeckMeters = 2.9F;
inline constexpr float kOpenAboveMeters = 0.8F;
inline constexpr float kCoveredMeters = -5.2F;
// The middle of the pavement robots take past a ramp, from the street's middle.
inline constexpr float kPastRampMeters = 8.25F;

// Whether this street may ever be dug up: a metro line would run below ground at
// one of its ends. Its slab is drawn with the ground, which can be cut.
[[nodiscard]] bool MayBeDug(const sim::City& city, const sim::CityEdge& street);
// What the city's guideway digs up today.
[[nodiscard]] Underground UndergroundOf(const sim::City& city);
// `whole` without the holes, as rectangles that do not overlap.
[[nodiscard]] std::vector<GroundRect> Without(const GroundRect& whole, std::span<const GroundRect> holes);

// Floors, walls and ceilings of ramps and tunnels, and the box of the station.
[[nodiscard]] MetroPieces UndergroundPieces(const sim::City& city);
// A platform below the street with its benches and the stairs up at both ends.
[[nodiscard]] MetroPieces BelowPlatformPieces(const PlatformFrame& frame);

// Whether a point (world units) is seen: above ground, no further than `near`
// meters from an opening, or anywhere while the station is open.
[[nodiscard]] bool SeenBelow(const Underground& underground, glm::vec3 point, bool open, float near = 0.5F);
// The walk with the points put in that keep it on the pavements of the blocks
// that are dug up. Its first and last points stay.
void KeepToPavements(const Underground& underground, std::vector<WalkPoint>& walk);

}  // namespace mechapunk
