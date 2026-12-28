// The streets and the stations of a new city's grid: where the rows and the
// columns stand, which streets are left out, and which crossings get a station.
// Moved out of City.cpp unchanged to keep the generation module small.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "CityInternal.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk::sim::city_build {

namespace {
bool IsConnected(std::uint32_t nodeCount, const std::vector<CityEdge>& edges,
                 const std::vector<bool>& removed) {
    std::vector<std::vector<std::uint32_t>> adjacency(nodeCount);
    for (std::size_t index = 0; index < edges.size(); ++index) {
        if (!removed[index]) {
            adjacency[edges[index].from.value].push_back(edges[index].to.value);
            adjacency[edges[index].to.value].push_back(edges[index].from.value);
        }
    }
    std::vector<bool> seen(nodeCount, false);
    std::vector<std::uint32_t> pending{0};
    seen[0] = true;
    std::uint32_t reached = 1;
    while (!pending.empty()) {
        const std::uint32_t node = pending.back();
        pending.pop_back();
        for (const std::uint32_t next : adjacency[node]) {
            if (!seen[next]) {
                seen[next] = true;
                ++reached;
                pending.push_back(next);
            }
        }
    }
    return reached == nodeCount;
}

// The distance in metres between two grid nodes.
std::uint32_t NodeDistanceMeters(const CityNode& a, const CityNode& b) {
    const double dx = static_cast<double>(a.x) - static_cast<double>(b.x);
    const double dz = static_cast<double>(a.z) - static_cast<double>(b.z);
    return static_cast<std::uint32_t>(std::lround(std::sqrt(dx * dx + dz * dz)));
}

constexpr std::array<std::string_view, 12> kStationNames{
    "Neon Square",  "Foundry Gate", "Old Grid",     "Chrome Market",
    "Circuit Park", "Signal Hill",  "Rust Docks",   "Ion Plaza",
    "Coil Street",  "Relay Yard",   "Static Cross", "Diode Row"};
}  // namespace

std::string StationName(std::uint32_t number) {
    std::string name{kStationNames.at(number % kStationNames.size())};
    if (number >= kStationNames.size()) {
        name += std::format(" {}", (number / kStationNames.size()) + 1);
    }
    return name;
}

void LayGrid(City& city, const CityParams& params, Pcg32& random) {
    const bool seedTown = params.city.seedTown != 0;
    const std::uint32_t size = params.gridSize;
    // Blocks differ in size (task X, decision 2): every column gap and then
    // every row gap is drawn from the range before any other draw, and a
    // node stands at the sum of the gaps before it.
    // REQ-164
    std::vector<std::int32_t> columnX{0};
    std::vector<std::int32_t> rowZ{0};
    columnX.reserve(size);
    rowZ.reserve(size);
    for (std::uint32_t gap = 1; gap < size; ++gap) {
        columnX.push_back(columnX.back() + static_cast<std::int32_t>(
            random.UniformInt(params.blockMinMeters, params.blockMaxMeters)));
    }
    for (std::uint32_t gap = 1; gap < size; ++gap) {
        rowZ.push_back(rowZ.back() + static_cast<std::int32_t>(
            random.UniformInt(params.blockMinMeters, params.blockMaxMeters)));
    }

    for (std::uint32_t row = 0; row < size; ++row) {
        for (std::uint32_t column = 0; column < size; ++column) {
            city.nodes.push_back(
                {.id = NodeId{(row * size) + column},
                 .x = columnX[column],
                 .z = rowZ[row]});
        }
    }

    // Stations at every second intersection, one in from the edge, so no
    // corner of the city is far from one. A seed town has none: its metro
    // opens when the town has spread (task K).
    const bool planned = seedTown || params.city.plannedMetro != 0;
    for (std::uint32_t row = static_cast<std::uint32_t>(params.city.stationOffset); !planned && row < size; row += static_cast<std::uint32_t>(params.city.stationSpacing)) {
        for (std::uint32_t column = static_cast<std::uint32_t>(params.city.stationOffset); column < size;
             column += static_cast<std::uint32_t>(params.city.stationSpacing)) {
            const auto number = static_cast<std::uint32_t>(city.stations.size());
            city.stations.push_back(
                {.node = NodeId{(row * size) + column}, .name = StationName(number)});
        }
    }

    std::vector<CityEdge> candidates;
    for (std::uint32_t row = 0; row < size; ++row) {
        for (std::uint32_t column = 0; column < size; ++column) {
            const std::uint32_t node = (row * size) + column;
            if (column + 1 < size) {
                candidates.push_back({.from = NodeId{node},
                                      .to = NodeId{node + 1},
                                      .lengthMeters = NodeDistanceMeters(
                                          city.nodes[node], city.nodes[node + 1])});
            }
            if (row + 1 < size) {
                candidates.push_back({.from = NodeId{node},
                                      .to = NodeId{node + size},
                                      .lengthMeters = NodeDistanceMeters(
                                          city.nodes[node], city.nodes[node + size])});
            }
        }
    }
    // Drop a few segments for less regular routes, keeping the city connected.
    std::vector<bool> removed(candidates.size(), false);
    for (std::size_t index = 0; index < candidates.size(); ++index) {
        if (random.UniformInt(1, static_cast<std::uint32_t>(params.city.streetRemovalOdds)) == 1) {
            removed[index] = true;
            if (!IsConnected(size * size, candidates, removed)) {
                removed[index] = false;
            }
        }
    }
    for (std::size_t index = 0; index < candidates.size(); ++index) {
        if (!removed[index]) {
            city.edges.push_back(candidates[index]);
        }
    }
}

}  // namespace mechapunk::sim::city_build
