// World::ReviewStreets: when a growing town runs out of free plots, a ring of
// new streets is laid around its grid, so construction always has land. The
// ring is appended to the city (a node's id is its index, so no id changes),
// and its corners become free plots.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {

// The distance in metres between two nodes of the grown grid.
std::uint32_t NodeDistanceMeters(const CityNode& a, const CityNode& b) {
    const double dx = static_cast<double>(a.x) - static_cast<double>(b.x);
    const double dz = static_cast<double>(a.z) - static_cast<double>(b.z);
    return static_cast<std::uint32_t>(std::lround(std::sqrt(dx * dx + dz * dz)));
}

}  // namespace

void World::ReviewStreets() {
    City& city = state_.city;
    const auto freePlotsMin = static_cast<std::size_t>(state_.settings.city.freePlotsMin);
    // With zoning, each side counts its own plots: a ring is laid when either
    // homes or workplaces run out of land on their side.
    const Zoning zoning = ZoningOf(city);
    const bool zoned = state_.settings.construction.zoning != 0;
    const auto plotsFor = [&](BuildingKind kind) {
        return static_cast<std::size_t>(std::ranges::count_if(city.lots, [&](const CityLot& lot) {
            return !zoned || zoning.Allows(kind, city.nodes[lot.node.value]);
        }));
    };
    if (freePlotsMin == 0 || city.nodes.empty() || city.edges.empty() ||
        std::min(plotsFor(BuildingKind::Habitat), plotsFor(BuildingKind::Workplace)) >= freePlotsMin) {
        return;
    }
    // The grid: its columns and rows are the distinct node x and z values,
    // so a city whose blocks differ in size grows the same way (task X).
    std::vector<std::int32_t> columns;
    std::vector<std::int32_t> rows;
    columns.reserve(city.nodes.size());
    rows.reserve(city.nodes.size());
    for (const CityNode& node : city.nodes) {
        columns.push_back(node.x);
        rows.push_back(node.z);
    }
    std::sort(columns.begin(), columns.end());
    columns.erase(std::unique(columns.begin(), columns.end()), columns.end());
    std::sort(rows.begin(), rows.end());
    rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
    if (static_cast<std::int64_t>(columns.size()) >=
        state_.settings.city.maxGridSize) {
        return;
    }

    // The ring stands one gap beyond the grid on every side; the gap is
    // drawn once per ring from the default range (task X, decision 2). Its
    // nodes take the grid's own column x and row z values, plus the four
    // ring corners.
    const std::int32_t gap = static_cast<std::int32_t>(state_.random.UniformInt(
        CityParams{}.blockMinMeters, CityParams{}.blockMaxMeters));
    const std::int32_t low = columns.front() - gap;
    const std::int32_t high = columns.back() + gap;
    const std::int32_t lowZ = rows.front() - gap;
    const std::int32_t highZ = rows.back() + gap;

    std::map<std::pair<std::int32_t, std::int32_t>, NodeId> at;
    for (const CityNode& node : city.nodes) {
        at[{node.x, node.z}] = node.id;
    }
    // The ring, walked once round from the north-west corner: every ring node
    // is appended, joined to the one before it, and, off the corners, to the
    // grid node it stands beside.
    std::vector<NodeId> ring;
    const auto addNode = [&](std::int32_t x, std::int32_t z) {
        const NodeId id{static_cast<std::uint32_t>(city.nodes.size())};
        city.nodes.push_back({.id = id, .x = x, .z = z});
        at[{x, z}] = id;
        for (std::uint32_t corner = 0; corner < kCornersPerNode; ++corner) {
            city.lots.push_back({.node = id, .corner = corner});
        }
        ring.push_back(id);
        return id;
    };
    const auto join = [&](NodeId from, NodeId to) {
        city.edges.push_back({.from = from,
                              .to = to,
                              .lengthMeters = NodeDistanceMeters(
                                  city.nodes[from.value], city.nodes[to.value])});
    };
    addNode(low, lowZ);
    for (const std::int32_t x : columns) {
        addNode(x, lowZ);
    }
    addNode(high, lowZ);
    for (const std::int32_t z : rows) {
        addNode(high, z);
    }
    addNode(high, highZ);
    for (auto column = columns.rbegin(); column != columns.rend(); ++column) {
        addNode(*column, highZ);
    }
    addNode(low, highZ);
    for (auto row = rows.rbegin(); row != rows.rend(); ++row) {
        addNode(low, *row);
    }
    for (std::size_t index = 0; index != ring.size(); ++index) {
        join(ring[index], ring[(index + 1) % ring.size()]);
    }
    // The spokes: each ring node beside the grid, to the grid node next to it.
    for (const NodeId id : ring) {
        const CityNode node = city.nodes[id.value];
        const bool northOrSouth = node.z == lowZ || node.z == highZ;
        const bool westOrEast = node.x == low || node.x == high;
        if (northOrSouth && westOrEast) {
            continue;  // A corner of the ring touches no grid node.
        }
        const std::int32_t inX =
            westOrEast ? (node.x == low ? columns.front() : columns.back())
                       : node.x;
        const std::int32_t inZ =
            northOrSouth ? (node.z == lowZ ? rows.front() : rows.back())
                         : node.z;
        join(id, at.at({inX, inZ}));
    }
    routes_ = RoutePlanner(city);
    // The nearest station of every node was worked out for the old nodes.
    nearestStation_.clear();
    metersToStation_.clear();
    ++cityVersion_;
}

}  // namespace mechapunk::sim
