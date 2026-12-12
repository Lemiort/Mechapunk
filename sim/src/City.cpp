#include "mechapunk/sim/City.hpp"

#include <algorithm>
#include <cmath>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "CityInternal.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace mechapunk::sim {

using namespace city_build;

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

}  // namespace

namespace {

// The distance in metres between two grid nodes.
std::uint32_t NodeDistanceMeters(const CityNode& a, const CityNode& b) {
    const double dx = static_cast<double>(a.x) - static_cast<double>(b.x);
    const double dz = static_cast<double>(a.z) - static_cast<double>(b.z);
    return static_cast<std::uint32_t>(std::lround(std::sqrt(dx * dx + dz * dz)));
}

// The smallest grid of at least kMinGridSize on which the buildings for
// `residents` take about kBuildingsPerNode of every intersection's corners.
std::uint32_t GridSizeFor(std::uint32_t residents, const CitySettings& cfg) {
    constexpr std::uint32_t kMinGridSize = 4;
    // Sizes at the average centrality of a grid's intersections, about 0.45.
    const double averageCentrality = 0.45 * Urbanity(residents);
    const double averageFloors =
        ((static_cast<std::uint32_t>(cfg.minFloors) + static_cast<std::uint32_t>(cfg.maxFloors)) / 2.0) +
        ((((static_cast<std::uint32_t>(cfg.minCentralFloors) + static_cast<std::uint32_t>(cfg.maxCentralFloors)) - (static_cast<std::uint32_t>(cfg.minFloors) + static_cast<std::uint32_t>(cfg.maxFloors))) / 2.0) *
         averageCentrality);
    const double averageJobs =
        ((static_cast<std::uint32_t>(cfg.minWorkplaceJobs) + static_cast<std::uint32_t>(cfg.maxWorkplaceJobs)) / 2.0) +
        ((((static_cast<std::uint32_t>(cfg.minCentralJobs) + static_cast<std::uint32_t>(cfg.maxCentralJobs)) -
           (static_cast<std::uint32_t>(cfg.minWorkplaceJobs) + static_cast<std::uint32_t>(cfg.maxWorkplaceJobs))) / 2.0) * averageCentrality);
    // Dormitories sleep about 8 a floor and other habitats about 3.5, over the
    // shapes their floors take (the plates the view draws): 12 and 5 on a
    // whole slab.
    constexpr double kBuildingsPerNode = 3.0;
    const double habitats = std::ceil(residents / (8.0 * averageFloors)) +
                            std::ceil(residents * (static_cast<std::uint32_t>(cfg.marketHomesPercent) / 100.0) /
                                      (3.5 * averageFloors));
    const double buildings = habitats + std::ceil(residents / averageJobs);
    const auto size =
        static_cast<std::uint32_t>(std::ceil(std::sqrt(buildings / kBuildingsPerNode)));
    return std::max(kMinGridSize, size);
}

constexpr std::array<std::string_view, 12> kStationNames{
    "Neon Square",  "Foundry Gate", "Old Grid",     "Chrome Market",
    "Circuit Park", "Signal Hill",  "Rust Docks",   "Ion Plaza",
    "Coil Street",  "Relay Yard",   "Static Cross", "Diode Row"};
}  // namespace

namespace city_build {
std::string StationName(std::uint32_t number) {
    std::string name{kStationNames.at(number % kStationNames.size())};
    if (number >= kStationNames.size()) {
        name += std::format(" {}", (number / kStationNames.size()) + 1);
    }
    return name;
}
}  // namespace city_build

namespace {

}  // namespace

City GenerateCity(const CityParams& requested, Pcg32& random,
                  EntityIdAllocator& ids) {
    CityParams params = requested;
    const bool seedTown = params.city.seedTown != 0;
    if (seedTown) {
        params.gridSize = static_cast<std::uint32_t>(params.city.seedGridSize);
    }
    if (params.gridSize == 0) {
        params.gridSize = GridSizeFor(params.residents, params.city);
    }
    if (params.gridSize < 2 || params.blockMinMeters == 0 ||
        params.blockMaxMeters < params.blockMinMeters) {
        throw std::invalid_argument(
            "A city needs at least a 2x2 grid and non-zero block length");
    }
    const std::uint32_t size = params.gridSize;
    City city;

    // Blocks differ in size (task X, decision 2): every column gap and then
    // every row gap is drawn from the range before any other draw, and a
    // node stands at the sum of the gaps before it.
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

    // Reserve one corner for every metro depot before any other building is
    // placed. A station node can host two depots (a row line and a column
    // line both start at the inner corner), so count them individually. The
    // builder cap of four corners then applies to habitats, workplaces and
    // depots alike, and no building is ever pushed outside its block.
    std::vector<std::uint32_t> depotNodes;
    for (const GridLine& line : DeriveGridLines(city)) {
        depotNodes.push_back(city.stations.at(line.stations.front()).node.value);
    }
    std::vector<std::uint32_t> buildingsAt(city.nodes.size(), 0);
    for (const std::uint32_t node : depotNodes) {
        ++buildingsAt.at(node);
    }

    // The land between the streets (task X, step X4), now that every edge
    // is laid: every `Make*` stands its building on a street edge here,
    // taking the lot's rectangle so no two lots stand on one another. The
    // grid's edges are all axis-aligned by construction, which `LandMap`
    // requires.
    LandMap land(city);

    // Dormitories until every robot has a dorm bed, and habitats until
    // there are homes on the market for kMarketHomesPercent of them,
    // whichever is shorter of its goal first.
    std::uint32_t habitats = 0;
    if (seedTown) {
        // The dormitory in the middle of the grid, the workshop next to it.
        const NodeId middle{(size / 2 * size) + (size / 2)};
        city.buildings.push_back(
            MakeSeedDormitory(params, random, city, land, buildingsAt, ids, middle));
        city.buildings.push_back(MakeSeedWorkshop(params, random, city, land,
                                                  buildingsAt, ids,
                                                  NodeId{middle.value + 1}));
        ++habitats;
    }
    std::uint64_t dormBeds = 0;
    std::uint64_t marketBeds = 0;
    const std::uint64_t marketGoal =
        (static_cast<std::uint64_t>(params.residents) * static_cast<std::uint32_t>(params.city.marketHomesPercent)) / 100;
    std::uint32_t storeRotation = 0;
    while (!seedTown && (dormBeds < params.residents || marketBeds < marketGoal)) {
        const bool dormitory =
            dormBeds < params.residents &&
            (marketBeds >= marketGoal ||
             dormBeds * marketGoal <= marketBeds * static_cast<std::uint64_t>(params.residents));
        Building habitat = MakeHabitat(params, random, city, land, buildingsAt,
                                       ids, ++habitats, storeRotation,
                                       dormitory);
        for (const Room& room : habitat.rooms) {
            if (room.kind == RoomKind::Apartment) {
                (room.apartmentClass == ApartmentClass::Dorm ? dormBeds : marketBeds) +=
                    room.capacity;
            }
        }
        city.buildings.push_back(std::move(habitat));
    }

    // One police station per 3000 robots, taking over a ground-floor store of
    // each habitat in turn; apartments and workplaces are never touched.
    const std::uint32_t wanted = params.residents / 3000;
    std::uint32_t placed = 0;
    for (Building& building : city.buildings) {
        if (placed >= wanted || building.kind != BuildingKind::Habitat) continue;
        for (Room& room : building.rooms) {
            if (room.floor == 0 && room.kind != RoomKind::Apartment) {
                room.kind = RoomKind::PoliceStation;
                room.name = std::format("Police Station {}", ++placed);
                room.capacity = 2;
                room.pricePercent = 100;
                room.visits = 0;
                break;
            }
        }
    }

    std::array<std::uint32_t, kWorkplaceTypes.size()> typeCounts{};
    std::uint32_t jobs = 0;
    while (!seedTown && jobs < params.residents) {
        Building workplace =
            MakeWorkplace(params, random, city, land, buildingsAt, ids, typeCounts);
        for (const Room& room : workplace.rooms) {
            jobs += room.capacity;
        }
        city.buildings.push_back(std::move(workplace));
    }

    // The cinemas and theaters (task S8c): venue buildings on lots of their
    // own, a pair for every 2500 residents and at least one of each. Drawn
    // after the workplaces, so no earlier draw moves.
    if (!seedTown) {
        const std::uint32_t pairs = std::max<std::uint32_t>(1, params.residents / 2500);
        for (const RoomKind kind : {RoomKind::Cinema, RoomKind::Theater}) {
            for (std::uint32_t number = 1; number <= pairs; ++number) {
                city.buildings.push_back(
                    MakeVenueBuilding(params, random, city, land, buildingsAt,
                                      ids, kind, number));
            }
        }
    }

    // One metro depot per line, at its first station's corner: a single crew
    // room where drivers change shifts, sized for one driver per train (floor
    // of two) so every run has a staffed cab. Staff rules come from
    // FindStaffRules, so the building carries no shift of its own. Its corner
    // was reserved in buildingsAt before the other buildings were placed.
    std::uint32_t depots = 0;
    // The metro's track, laid from the stations this city just placed: the
    // guideway graph and one saved line per grid line, in `Metro`'s order.
    // Generation and a growing town both lay the grid this way, so the track
    // is saved state rather than something derived again at load (task N,
    // step N2b). It is laid before the depots because the crew room's size is
    // the line's train count, which the timetable over this track gives.
    // Laying draws no random numbers.
    {
        LaidNetwork laid = LayGridTracks(city);
        city.guideway = std::move(laid.guideway);
        city.lines = std::move(laid.lines);
    }
    const Metro metro(city);
    for (std::uint32_t index = 0; index < metro.Lines().size(); ++index) {
        const MetroLine& line = metro.Lines()[index];
        const NodeId depotNode{city.stations.at(line.stations.front()).node};
        Building depot{.id = ids.Allocate(),
                       .name = std::format("Metro Depot {}", ++depots),
                       .kind = BuildingKind::Workplace,
                       .entrance = depotNode,
                       .floors = 1,
                       .shift = {},
                       .rooms = {}};
        depot.rooms.push_back(
            {.id = ids.Allocate(),
             .name = std::format("Crew Room {}", depots),
             .kind = RoomKind::CrewRoom,
             .floor = 0,
             .capacity = std::max<std::uint32_t>(2, line.trains)});
        // A depot is one floor high, so it is dressed as a plain box or as
        // a single-storey workshop with roof lights.
        depot.style = StyleOf(depot.kind, depot.id, depot.floors);
        // The depot stands on the street along its line (task X, step X4):
        // a frontage near the first station's corner, reach 0 - only the
        // edges touching that corner - and only the edges along the line's
        // axis, so the depot faces the street its trains run on (a row
        // line's edges have equal z, a column line's equal x). As with the
        // other buildings the depot stands where `EntranceOf` puts it, on
        // the nearer end of its frontage when that end holds a free
        // corner; its own corner stays reserved in `buildingsAt` as now.
        // When no frontage fits, the depot keeps its corner with no
        // frontage set.
        const std::function<bool(const CityEdge&)> alongLine =
            [&line, &city](const CityEdge& edge) {
                return line.axis == LineAxis::Row
                           ? city.nodes[edge.from.value].z ==
                                 city.nodes[edge.to.value].z
                           : city.nodes[edge.from.value].x ==
                                 city.nodes[edge.to.value].x;
            };
        if (const std::optional<Frontage> frontage = FindFrontage(
                city, land, depotNode, depot.lotWidth, depot.lotDepth, 0,
                alongLine)) {
            const NodeId nearer = EntranceOf(city, *frontage, depot.lotWidth);
            if (nearer == depotNode ||
                buildingsAt.at(nearer.value) < kCornersPerNode) {
                if (nearer != depotNode) {
                    ++buildingsAt.at(nearer.value);
                }
                depot.frontage = *frontage;
                depot.entrance = nearer;
                land.Take(LotRect(city, depot.frontage, depot.lotWidth,
                                  depot.lotDepth));
            }
        }
        city.lines.at(index).depot = depot.id;
        city.buildings.push_back(std::move(depot));
    }

    // Every corner of an intersection that no building stands on is a free
    // plot: the view draws a park there and construction raises a building
    // on it. The view puts a node's buildings on its first corners in id
    // order, which is the order `buildings` are kept in, so the free plots
    // are the slots after the buildings at that node, listed by node and
    // then corner.
    std::vector<std::uint32_t> taken(city.nodes.size(), 0);
    for (const Building& building : city.buildings) {
        ++taken.at(building.entrance.value);
    }
    for (std::size_t node = 0; node < taken.size(); ++node) {
        for (std::uint32_t corner = taken.at(node); corner < kCornersPerNode;
             ++corner) {
            city.lots.push_back({.node = NodeId{static_cast<std::uint32_t>(node)},
                                 .corner = corner});
        }
    }
    // Every line's depot track, now that every building has its corner.
    for (std::uint32_t line = 0; line < city.lines.size(); ++line) {
        LayDepotTrack(city, line);
    }
    return city;
}

}  // namespace mechapunk::sim
