// The streets and the stations of a new city's grid: where the rows and the
// columns stand, which streets are left out, and which crossings get a station.
// Its middle is the civic centre (Centre.hpp).
#include <array>
#include <cmath>
#include <cstddef>
#include <algorithm>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "CityInternal.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"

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
    std::vector<std::int32_t> columnGaps;
    std::vector<std::int32_t> rowGaps;
    for (std::vector<std::int32_t>* gaps : {&columnGaps, &rowGaps}) {
        for (std::uint32_t gap = 1; gap < size; ++gap) {
            gaps->push_back(static_cast<std::int32_t>(
                random.UniformInt(params.blockMinMeters, params.blockMaxMeters)));
        }
    }
    // The blocks round the square have lengths of their own. REQ-302
    const std::optional<std::uint32_t> centre = CentreBlock(size);
    if (centre) {
        FixCentreGaps(*centre, columnGaps, rowGaps);
    }
    std::vector<std::int32_t> columnX{0};
    std::vector<std::int32_t> rowZ{0};
    for (std::uint32_t gap = 0; gap + 1 < size; ++gap) {
        columnX.push_back(columnX.back() + columnGaps[gap]);
        rowZ.push_back(rowZ.back() + rowGaps[gap]);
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
    // With a centre the pattern is moved so that the crossing at the square's
    // south-west corner is one of its stations, and the streets the ramps
    // there leave no room on get none. REQ-302
    const auto spacing = static_cast<std::uint32_t>(params.city.stationSpacing);
    const auto offset = static_cast<std::uint32_t>(params.city.stationOffset);
    // No line starts at the city's edge: its depot stands beyond its first
    // station.
    const auto first = [&](std::uint32_t through) {
        const std::uint32_t phase = through % spacing;
        return phase == 0 ? spacing : phase;
    };
    const std::uint32_t firstRow = centre ? first(*centre + 1) : offset;
    const std::uint32_t firstColumn = centre ? first(*centre) : offset;
    for (std::uint32_t row = firstRow; !planned && row < size; row += spacing) {
        for (std::uint32_t column = firstColumn; column < size; column += spacing) {
            if (centre && (row == *centre || row == *centre + 2 || column == *centre + 1)) {
                continue;
            }
            const auto number = static_cast<std::uint32_t>(city.stations.size());
            city.stations.push_back(
                {.node = NodeId{(row * size) + column}, .name = StationName(number)});
        }
    }

    // A line through the interchange runs on past it both ways: where the
    // pattern has no station beyond it, the next crossing at street decks gets
    // one. In a city so small that this is the northern edge the column has no
    // level street for a depot, and no line. REQ-314
    if (centre && !planned) {
        const std::uint32_t row = *centre + 1;
        const std::uint32_t column = *centre;
        const auto beyond = [&](bool alongX, bool onward, std::uint32_t skip) {
            const std::uint32_t from = alongX ? column : row;
            const auto nodeAt = [&](std::uint32_t place) {
                return NodeId{alongX ? (row * size) + place : (place * size) + column};
            };
            const auto served = [&](const Station& station) {
                const CityNode& at = city.nodes[station.node.value];
                const std::int32_t off = alongX ? at.x - columnX[column] : at.z - rowZ[row];
                return (alongX ? at.z == rowZ[row] : at.x == columnX[column]) && (onward ? off > 0 : off < 0);
            };
            const std::uint32_t steps = skip + 1;
            if (std::ranges::any_of(city.stations, served) || (onward ? from + steps >= size : from < steps)) {
                return;
            }
            const auto number = static_cast<std::uint32_t>(city.stations.size());
            city.stations.push_back({.node = nodeAt(onward ? from + steps : from - steps),
                                     .name = StationName(number)});
        };
        beyond(true, false, 0);
        beyond(true, true, 1);
        if (row > 2) {
            beyond(false, false, 1);
        }
        beyond(false, true, 1);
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
            const CityEdge& street = candidates[index];
            if (centre && CentreKeepsStreet(*centre, street.from.value / size,
                                            street.from.value % size,
                                            street.to.value == street.from.value + 1)) {
                continue;
            }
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
    if (centre) {
        city.centre = LayCentre(city, size, *centre);
    }
}

std::optional<Frontage> SeedFrontage(const City& city, const LandMap& land, SquareSide side,
                                     NodeId node, std::uint32_t width, std::uint32_t depth) {
    if (city.centre) {
        const Frontage frontage = FrontageAtSquare(city, side, width);
        if (FrontageKeepsSpokeClear(city, frontage, width) &&
            land.Fits(LotRect(city, frontage, width, depth))) {
            return frontage;
        }
    }
    const std::optional<Frontage> frontage = FindFrontage(city, land, node, width, depth, 2);
    return frontage && EntranceOf(city, *frontage, width) == node ? frontage : std::nullopt;
}

}  // namespace mechapunk::sim::city_build
