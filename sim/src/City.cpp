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
#include "mechapunk/sim/Land.hpp"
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

namespace {

// The city on a grid of `params.gridSize` (task X, step X8c3): throws
// `OutOfLand` when its buildings find no land or would take more than
// `city.builtFrontagePercent` of its street frontage; `progress` says how
// much of its homes and jobs stood by then, 0 to 1.
// REQ-171
City GenerateAt(const CityParams& params, Pcg32& random, EntityIdAllocator& ids,
                double& progress) {
    // REQ-044
    const bool seedTown = params.city.seedTown != 0;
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

    // The land between the streets (task X, step X4), now that every edge
    // is laid: every `Make*` stands its building on a street edge here,
    // taking the lot's rectangle so no two lots stand on one another. The
    // grid's edges are all axis-aligned by construction, which `LandMap`
    // requires.
    LandMap land(city);
    // The density (task X, decision D2 of X8): the buildings' lots, each
    // with its margins, take at most this share of the street frontage.
    const std::uint64_t frontage = FrontageMeters(city);
    std::uint64_t built = 0;
    const auto stand = [&](Building building) {
        built += building.lotWidth + (2 * static_cast<std::uint64_t>(kLotMarginMeters));
        city.buildings.push_back(std::move(building));
        if (!seedTown &&
            built * 100 > static_cast<std::uint64_t>(params.city.builtFrontagePercent) * frontage) {
            throw OutOfLand{};
        }
    };

    // One metro depot per line, at its first station's corner, laid before
    // any other building so the yard's land by the station is free (task X,
    // step X8a: where the habitats stand must not move it): a single crew
    // room where drivers change shifts, sized for one driver per train (floor
    // of two) so every run has a staffed cab. Staff rules come from
    // FindStaffRules, so the building carries no shift of its own.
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
        // The depot stands on the street along its line (task X, step X4):
        // the frontage `DepotFrontageAt` finds near the first station's
        // node, and it stands where `EntranceOf` puts it - the edge end
        // nearer the lot (task X, step X7c2), the way every other building
        // does. When no frontage fits, the line gets no depot now: the
        // metro authority raises one later, on a node where the land fits
        // (a building without a frontage is invalid, task X, step X7c3).
        const std::optional<Frontage> frontage =
            DepotFrontageAt(city, land, index, depotNode);
        if (!frontage) {
            continue;
        }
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
        depot.frontage = *frontage;
        depot.entrance = EntranceOf(city, depot.frontage, depot.lotWidth);
        land.Take(LotRect(city, depot.frontage, depot.lotWidth,
                          depot.lotDepth));
        city.lines.at(index).depot = depot.id;
        city.buildings.push_back(std::move(depot));
    }

    // Dormitories until every robot has a dorm bed, and habitats until
    // there are homes on the market for kMarketHomesPercent of them,
    // whichever is shorter of its goal first.
    std::uint32_t habitats = 0;
    if (seedTown) {
        // The dormitory in the middle of the grid, the workshop next to it.
        const NodeId middle{(size / 2 * size) + (size / 2)};
        city.buildings.push_back(
            MakeSeedDormitory(params, random, city, land, ids, middle));
        city.buildings.push_back(MakeSeedWorkshop(params, random, city, land,
                                                  ids, NodeId{middle.value + 1}));
        ++habitats;
    }
    std::uint64_t dormBeds = 0;
    std::uint64_t marketBeds = 0;
    const std::uint64_t marketGoal =
        (static_cast<std::uint64_t>(params.residents) * static_cast<std::uint32_t>(params.city.marketHomesPercent)) / 100;
    std::uint32_t storeRotation = 0;
    std::uint32_t jobs = 0;
    // How much of the city stands: its dorm beds, market beds and jobs, each
    // up to its goal, over the three goals.
    const auto measure = [&] {
        const double goals = (2.0 * params.residents) + static_cast<double>(marketGoal);
        progress = goals > 0.0 ? (static_cast<double>(std::min<std::uint64_t>(dormBeds, params.residents)) +
                                  static_cast<double>(std::min(marketBeds, marketGoal)) +
                                  std::min(jobs, params.residents)) / goals
                               : 0.0;
    };
    while (!seedTown && (dormBeds < params.residents || marketBeds < marketGoal)) {
        const bool dormitory =
            dormBeds < params.residents &&
            (marketBeds >= marketGoal ||
             dormBeds * marketGoal <= marketBeds * static_cast<std::uint64_t>(params.residents));
        Building habitat = MakeHabitat(params, random, city, land, ids,
                                       ++habitats, storeRotation, dormitory);
        for (const Room& room : habitat.rooms) {
            if (room.kind == RoomKind::Apartment) {
                (room.apartmentClass == ApartmentClass::Dorm ? dormBeds : marketBeds) +=
                    room.capacity;
            }
        }
        measure();
        stand(std::move(habitat));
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
    while (!seedTown && jobs < params.residents) {
        Building workplace =
            MakeWorkplace(params, random, city, land, ids, typeCounts);
        for (const Room& room : workplace.rooms) {
            // A venue's jobs are its staff, a shift's worth for every
            // `guestsPerWorker` places (task Z, step Z3), not its guests.
            const StaffRules* staff = FindStaffRules(room.kind);
            jobs += staff != nullptr
                        ? staff->shifts * std::max<std::uint32_t>(
                                              1, room.capacity / staff->guestsPerWorker)
                        : room.capacity;
        }
        measure();
        stand(std::move(workplace));
    }

    // The cinemas and theaters (task S8c): venue buildings on lots of their
    // own, a pair for every 2500 residents and at least one of each. Drawn
    // after the workplaces, so no earlier draw moves.
    // REQ-151
    if (!seedTown) {
        const std::uint32_t pairs = std::max<std::uint32_t>(1, params.residents / 2500);
        for (const RoomKind kind : {RoomKind::Cinema, RoomKind::Theater}) {
            for (std::uint32_t number = 1; number <= pairs; ++number) {
                stand(MakeVenueBuilding(params, random, city, land, ids, kind, number));
            }
        }
    }

    // Free plots are the land itself now (task X, step X7c3 removed the
    // corner records): `FindFrontage` and the ring's `plotsFor` count the
    // land a node's frontages leave.
    // Every line's depot track, now that every building stands.
    for (std::uint32_t line = 0; line < city.lines.size(); ++line) {
        LayDepotTrack(city, line);
    }
    return city;
}

}  // namespace

City GenerateCity(const CityParams& requested, Pcg32& random, EntityIdAllocator& ids) {
    CityParams params = requested;
    double progress = 0.0;
    // A seed town and a grid asked for are laid as asked.
    if (params.city.seedTown != 0 || params.gridSize != 0) {
        if (params.city.seedTown != 0) {
            params.gridSize = static_cast<std::uint32_t>(params.city.seedGridSize);
        }
        try {
            return GenerateAt(params, random, ids, progress);
        } catch (const OutOfLand&) {
            throw std::runtime_error(std::format("{} residents do not fit a {}x{} grid", params.residents,
                                                 params.gridSize, params.gridSize));
        }
    }
    // Otherwise the city grows until its buildings fit (task X, decision D3
    // of X8): from a 4 x 4 grid, again from the same seed on a bigger grid
    // whenever the land runs out. Frontage grows with the square of the size,
    // so the next size is the size times sqrt(1 / progress), at least one more
    // and at most double.
    constexpr std::uint32_t kFirstGridSize = 4;
    constexpr std::uint32_t kLargestGridSize = 256;
    for (std::uint32_t size = kFirstGridSize; size <= kLargestGridSize;) {
        Pcg32 tryRandom = random;
        EntityIdAllocator tryIds = ids;
        params.gridSize = size;
        try {
            City city = GenerateAt(params, tryRandom, tryIds, progress);
            random = tryRandom;
            ids = tryIds;
            return city;
        } catch (const OutOfLand&) {
            const double grown = std::ceil(size * std::sqrt(1.0 / std::max(progress, 0.05)));
            size = static_cast<std::uint32_t>(std::clamp(grown, size + 1.0, 2.0 * size));
        }
    }
    throw std::runtime_error(std::format("{} residents do not fit any grid", params.residents));
}

}  // namespace mechapunk::sim
