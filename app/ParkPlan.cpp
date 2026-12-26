// REQ-168
// REQ-289
// See ParkPlan.hpp.

#include "ParkPlan.hpp"

#include <algorithm>
#include <iterator>
#include <set>
#include <tuple>

namespace mechapunk {
namespace {

constexpr std::uint32_t kDepthMeters = 16;
constexpr std::uint32_t kMinMeters = 16;
constexpr std::uint32_t kMaxMeters = 40;
// Apart from the simulation's, so parks never affect it.
constexpr std::uint64_t kStream = 100;
// Lots this near count: each keeps a margin of its own.
constexpr std::int32_t kReach = 2 * sim::kLotMarginMeters;

auto Corners(const sim::LandRect& rect) { return std::tie(rect.x0, rect.z0, rect.x1, rect.z1); }

bool Before(const sim::LandRect& a, const sim::LandRect& b) { return Corners(a) < Corners(b); }

ParkPlan::Square SquareOf(const sim::LandRect& lot) {
    const auto along = [](std::int32_t from, std::int32_t to) {
        const std::int32_t middle = (from + to) / 2;
        return (middle - (middle < 0 ? ParkPlan::kSquareMeters - 1 : 0)) / ParkPlan::kSquareMeters;
    };
    return {along(lot.x0, lot.x1), along(lot.z0, lot.z1)};
}

// The ground from the city's first node to its last.
sim::LandRect GridOf(const sim::City& city) {
    sim::LandRect grid;
    for (const sim::CityNode& node : city.nodes) {
        grid = {.x0 = std::min(grid.x0, node.x), .z0 = std::min(grid.z0, node.z), .x1 = std::max(grid.x1, node.x), .z1 = std::max(grid.z1, node.z)};
    }
    return grid;
}

// Every stretch of the side where the smallest park fits gets one, as wide as
// fits up to the cap; the next starts after it. A park whose middle is outside
// the grid is left out.
std::vector<ParkLot> ParksOn(const sim::City& city, const sim::LandMap& land, const sim::LandRect& grid, std::size_t index,
                             std::int32_t side) {
    const sim::CityEdge& edge = city.edges[index];
    const auto lotAt = [&](std::uint32_t offset, std::uint32_t width) {
        return sim::LotRect(city, sim::Frontage{edge.from, edge.to, side, offset}, width, kDepthMeters);
    };
    std::vector<ParkLot> parks;
    std::uint32_t offset = 0;
    while (offset + kMinMeters <= edge.lengthMeters) {
        if (!land.Fits(lotAt(offset, kMinMeters))) {
            ++offset;
            continue;
        }
        std::uint32_t width = kMinMeters;
        while (width < kMaxMeters && offset + width + 1 <= edge.lengthMeters && land.Fits(lotAt(offset, width + 1))) {
            ++width;
        }
        const sim::LandRect lot = lotAt(offset, width);
        const std::int32_t x = lot.x0 + lot.x1;
        const std::int32_t z = lot.z0 + lot.z1;
        if (x > 2 * grid.x0 && z > 2 * grid.z0 && x < 2 * grid.x1 && z < 2 * grid.z1) {
            parks.push_back({.lot = lot,
                             .stream = kStream + 1 + (((static_cast<std::uint64_t>(index) * 2) + (side > 0 ? 0 : 1)) * 4096) + offset});
        }
        offset += width;
    }
    return parks;
}

}  // namespace

std::vector<ParkPlan::Square> ParkPlan::Update(const sim::City& city) {
    std::vector<sim::LandRect> taken;
    for (const sim::Building& building : city.buildings) {
        if (building.frontage.IsSet()) {
            taken.push_back(sim::LotRect(city, building.frontage, building.lotWidth, building.lotDepth));
        }
    }
    std::ranges::sort(taken, Before);
    // New streets take land and move the grid's edge.
    const bool grew = city.nodes.size() != nodes_;
    std::vector<sim::LandRect> changed;
    std::ranges::set_symmetric_difference(taken, taken_, std::back_inserter(changed), Before);
    taken_ = std::move(taken);
    nodes_ = city.nodes.size();
    std::set<Square> squares;
    if (!grew && changed.empty()) {
        return {};
    }
    const sim::LandMap land = sim::LandOf(city);
    const sim::LandRect grid = GridOf(city);
    for (std::size_t index = 0; index < city.edges.size(); ++index) {
        const sim::CityEdge& edge = city.edges[index];
        for (const std::int32_t side : {1, -1}) {
            sim::LandRect front = sim::LotRect(city, sim::Frontage{edge.from, edge.to, side, 0}, edge.lengthMeters, kDepthMeters);
            front = {.x0 = front.x0 - kReach, .z0 = front.z0 - kReach, .x1 = front.x1 + kReach, .z1 = front.z1 + kReach};
            if (!grew && std::ranges::none_of(changed, [&](const sim::LandRect& lot) { return sim::Overlaps(front, lot); })) {
                continue;
            }
            std::vector<ParkLot> now = ParksOn(city, land, grid, index, side);
            std::vector<ParkLot>& before = parks_[{index, side}];
            const auto same = [](const ParkLot& a, const ParkLot& b) { return a.stream == b.stream && Corners(a.lot) == Corners(b.lot); };
            if (std::ranges::equal(now, before, same)) {
                continue;
            }
            for (const auto* parks : {&now, &before}) {
                for (const ParkLot& park : *parks) {
                    squares.insert(SquareOf(park.lot));
                }
            }
            before = std::move(now);
        }
    }
    return {squares.begin(), squares.end()};
}

std::vector<ParkLot> ParkPlan::In(Square square) const {
    std::vector<ParkLot> found;
    for (const auto& [side, parks] : parks_) {
        std::ranges::copy_if(parks, std::back_inserter(found), [&](const ParkLot& park) { return SquareOf(park.lot) == square; });
    }
    return found;
}

}  // namespace mechapunk
