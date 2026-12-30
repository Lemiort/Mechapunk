#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <unordered_map>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Ids.hpp"

namespace mechapunk::sim {

// REQ-165
// The land between the streets (task X): a 1 m grid on which buildings
// stand, as in the building lab. Land is derived and never saved; only each
// building's frontage is saved (task X, step X4). The decisions it sums up
// (git history: docs/tasks/X-streets-and-land.md):
//
// - Decision 3, the 1 m land grid. Coordinates are whole metres. Streets
//   cover a rectangle 11 m either side of each edge's centre line, running
//   11 m past both its nodes, so the intersection square is covered too.
//   A building's lot is a rectangle of whole metres.
// - Decision 4, a frontage is where a building stands: the street edge, as
//   its `from` and `to` node ids in the order `City::edges` stores them;
//   `side`, +1 the right of the direction from `from` to `to` and -1 the
//   left (right of a direction (dx, dz) is (-dz, dx) in the x-east, z-south
//   plane); and `offset`, metres along the edge from `from`'s centre to the
//   lot's first metre. The lot runs along the street over [offset, offset +
//   width) and back from it over [11, 11 + depth) on its side.
// - Decision 5, buildings stand right next to the street, their entrance on
//   it. The entrance node stays as it is (`Building::entrance`, the nearer
//   end of its edge, `EntranceOf`), so walking in the sim does not change.
// - Decision 6, facing. A building faces its street. In quarter turns about
//   +y, yaw = 90 degrees x facing: 0 front toward +z, 1 toward +x, 2 toward
//   -z, 3 toward -x (`FacingOf`).

// Every building keeps a 1 m gap round its footprint: `LotRect` stands the
// footprint 1 m in from its plot (the frontage's offset and the street
// line), and `LandMap` counts that ring as taken and wants it clear for a
// new lot, so neighbours stand 2 m apart and 1 m back from the street.
inline constexpr std::int32_t kLotMarginMeters = 1;

// A rectangle of the land is a `LandRect` (Centre.hpp).

// True when the two rectangles share at least one cell.
[[nodiscard]] bool Overlaps(const LandRect& a, const LandRect& b) noexcept;

// The rectangle a lot of `width` by `depth` metres takes on `frontage`, the
// building's footprint: along the street over [offset + m, offset + m +
// width), and back from the street line - 11 m from the centre line,
// `kStreetHalfMeters` - over [11 + m, 11 + m + depth) on the frontage's side,
// m being `kLotMarginMeters`. The frontage must stand on an axis-aligned
// edge of the city; otherwise throws `std::invalid_argument`.
[[nodiscard]] LandRect LotRect(const City& city, const Frontage& frontage,
                               std::uint32_t width, std::uint32_t depth);

// Which way the building on `frontage` faces (decision 6): it faces its
// street, opposite the side's direction. The quarter turns about +y, yaw =
// 90 degrees x facing: 0 front toward +z, 1 toward +x, 2 toward -z, 3
// toward -x. Throws `std::invalid_argument` when the frontage does not stand
// on an axis-aligned edge of the city.
[[nodiscard]] std::uint8_t FacingOf(const City& city,
                                    const Frontage& frontage);

// The entrance node of the building on `frontage` (decision 5): the end of
// the edge nearer the middle of the lot along the street, `from` on a tie.
// Throws `std::invalid_argument` when the frontage does not stand on an
// axis-aligned edge of the city.
// REQ-166
[[nodiscard]] NodeId EntranceOf(const City& city, const Frontage& frontage,
                                std::uint32_t width);

// True when a lot of `width` metres may stand on `frontage` by the placement
// rules `FrontageOn` gives: the plot - the lot and its `kLotMarginMeters` ring
// at both ends along the street - fits the edge's length, and on a side a
// future ring's spoke would come from (the side faces away from the city's
// bounding column or row) it keeps `kStreetHalfMeters` clear of both the
// edge's ends (task X, step X4). A frontage `FindFrontage` returns always
// keeps it, so a kept old frontage - which `land.Fits` alone does not vouch
// for once the new lot is wider than the old one's - is checked against the
// new lot's width here. Throws `std::invalid_argument` when the frontage does
// not stand on an axis-aligned edge of the city.
[[nodiscard]] bool FrontageKeepsSpokeClear(const City& city,
                                           const Frontage& frontage,
                                           std::uint32_t width);

// REQ-026
// The land a city has: its streets (decision 3) and the lots taken on it.
// Derived from a City and never saved. Taken rectangles are indexed in
// buckets of 64 m squares (`std::unordered_map` keyed by bucket x and z),
// so `Fits` checks only the nearby rectangles.
class LandMap {
public:
    // Covers the streets of `city`: every edge as a rectangle 11 m either
    // side of its centre line, running 11 m past both its nodes, so the
    // intersection squares are covered too. Every edge must be axis-aligned.
    // The land kept for the civic centre (`CentreLand`) is taken from the start.
    explicit LandMap(const City& city);

    // Takes a rectangle - a building's lot stands on it, it no longer fits -
    // and the `kLotMarginMeters` ring round it.
    void Take(const LandRect& rect);

    // True when the rectangle, with the `kLotMarginMeters` ring round it,
    // overlaps no street and nothing taken.
    [[nodiscard]] bool Fits(const LandRect& rect) const;

private:
    // A bucket of 64 m squares, its bucket coordinates (x and z already
    // divided by 64) packed into one integer.
    using Bucket = std::uint64_t;

    [[nodiscard]] static Bucket BucketOf(std::int32_t x,
                                         std::int32_t z) noexcept;
    // Indexes the rectangle in every bucket its cells touch.
    static void Index(std::unordered_map<Bucket, std::vector<LandRect>>& buckets,
                      const LandRect& rect);

    std::unordered_map<Bucket, std::vector<LandRect>> streets_;
    std::unordered_map<Bucket, std::vector<LandRect>> taken_;
};

// The city's land as it stands: its streets plus the lot of every building
// whose frontage is set, so a building raised later finds the free land
// around the buildings already standing (task X, step X5b). Derived from
// the city and never saved.
[[nodiscard]] LandMap LandOf(const City& city);

// The street frontage of a city in metres (task X, step X8c1): both sides of
// every edge, less the 11 m the crossing covers at each end -
// `2 * max(0, lengthMeters - 2 * kStreetHalfMeters)` summed over the edges.
// Generation's density is the share of it the buildings' lots take
// (`CitySettings::builtFrontagePercent`).
// REQ-171
[[nodiscard]] std::uint64_t FrontageMeters(const City& city);

// The first frontage near `near` on which a lot of `width` by `depth`
// metres fits the free land, or nothing. Edges touching `near` in
// `City::edges` order, skipping those `street` rejects when it is set, side
// +1 then -1; offsets in 1 m steps outward from the end at `near` - up from
// 0 when `near` is `from`, down from `length - width` when it is `to`. The
// first that `Fits` wins. When none fits, the same over nodes 1 to `reach`
// edge hops away, breadth first, nodes in id order at each hop.
// Deterministic: no random draws.
// REQ-167
[[nodiscard]] std::optional<Frontage> FindFrontage(
    const City& city, const LandMap& land, NodeId near, std::uint32_t width,
    std::uint32_t depth, std::uint32_t reach,
    const std::function<bool(const CityEdge&)>& street = {});

// The gap from the edge of the grid to a new ring of streets: `drawn`, or what
// clears the deepest lot that reaches past the grid's bounding box. Such a lot
// stands 11 m from its street's centre line with its clearance
// (`kLotMarginMeters`) before and behind, and the ring's street is as wide.
// REQ-050
[[nodiscard]] std::int32_t ClearRingGap(const City& city, std::int32_t drawn);

}  // namespace mechapunk::sim