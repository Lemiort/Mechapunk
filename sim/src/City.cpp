#include "mechapunk/sim/City.hpp"

#include <algorithm>
#include <cmath>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "CityFitOut.hpp"
#include "CityInternal.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Trade.hpp"
#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace mechapunk::sim {

using namespace city_build;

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
    LayGrid(city, params, random);

    // The land between the streets (task X, step X4), now that every edge
    // is laid: every `Make*` stands its building on a street edge here,
    // taking the lot's rectangle so no two lots stand on one another. The
    // grid's edges are all axis-aligned by construction, which `LandMap`
    // requires.
    LandMap land(city);
    // City Hall, the station and the square stand from the first day, before anything else
    // is built; the land they stand on was kept for them.
    // REQ-304
    // REQ-308
    if (city.centre) {
        RaiseCityHall(city, ids, static_cast<std::uint32_t>(params.city.deskAreaSquareMeters));
        RaiseStation(city, ids);
        RaiseSquare(city, ids);
    }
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
        // The depot stands on the street along its line (task X, step X4), as
        // near its first station as the land and its track fit, and where
        // `EntranceOf` puts it - the edge end nearer the lot (task X, step
        // X7c2), the way every other building does. When nothing fits, the
        // line gets no depot now: the metro authority raises one later (a
        // building without a frontage is invalid, task X, step X7c3).
        const std::optional<DepotPlace> place = FindDepotPlace(city, land, index);
        if (!place) {
            continue;
        }
        Building depot{.id = ids.Allocate(),
                       .name = std::format("Metro Depot {}", ++depots),
                       .kind = BuildingKind::Workplace,
                       .entrance = place->node,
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
        depot.frontage = place->frontage;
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
        // The dormitory west of the square, the workshop east of it (REQ-302);
        // the settings allow no town too small for a square.
        const NodeId middle = city.centre ? city.centre->corners[0]
                                          : NodeId{(size / 2 * size) + (size / 2)};
        city.buildings.push_back(
            MakeSeedDormitory(params, random, city, land, ids, middle));
        city.buildings.push_back(MakeSeedWorkshop(params, random, city, land,
                                                  ids, NodeId{middle.value + 1}));
        city.buildings.push_back(MakeSeedHospital(params, city, land, ids, middle));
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

    // A clinic for every 2500 robots and at least one, each in the store of a
    // habitat that is not the only one of its kind. A seed town opens its own.
    // REQ-370
    std::map<RoomKind, int> stores;
    for (const Building& building : city.buildings) {
        for (const Room& room : building.rooms) {
            ++stores[room.kind];
        }
    }
    const auto makeClinic = [&](Room& room) {
        --stores[room.kind];
        ++stores[RoomKind::Clinic];
        const VenueRules& rules = *FindVenueRules(RoomKind::Clinic);
        const auto names = VenueNames(RoomKind::Clinic);
        room.kind = RoomKind::Clinic;
        room.name = std::string{names[random.UniformInt(0, static_cast<std::uint32_t>(names.size() - 1))]};
        room.capacity = random.UniformInt(rules.minCapacity, rules.maxCapacity);
    };
    std::uint32_t clinics = seedTown ? 0 : std::max<std::uint32_t>(1, params.residents / 2500);
    for (Building& building : city.buildings) {
        for (Room& room : building.rooms) {
            if (clinics > 0 && building.kind == BuildingKind::Habitat && room.floor == 0 && IsVenue(room.kind) && stores[room.kind] > 1) {
                --clinics;
                makeClinic(room);
                break;
            }
        }
    }

    // With no store to spare the first one takes an empty unit, else any store.
    for (const bool vacant : {true, false}) {
        for (Building& building : city.buildings) {
            for (Room& room : building.rooms) {
                if (!seedTown && stores[RoomKind::Clinic] == 0 && building.kind == BuildingKind::Habitat && room.floor == 0 &&
                    (vacant ? room.kind == RoomKind::VacantStore : IsVenue(room.kind))) {
                    makeClinic(room);
                }
            }
        }
    }

    // The courier depots a city starts with, in empty units first, else in a
    // store of each habitat from the last one back that is not the only one of
    // its kind. A seed town's dormitory has its own.
    // REQ-325
    const std::int64_t courierDepots = seedTown ? 0 : DepotsFor(params.delivery, params.residents);
    std::int64_t opened = 0;
    const auto turn = [&](Building& building, bool emptyOnly) {
        for (Room& room : building.rooms) {
            if (opened < courierDepots && building.kind == BuildingKind::Habitat && room.floor == 0 &&
                (room.kind == RoomKind::VacantStore || (!emptyOnly && IsVenue(room.kind) && stores[room.kind] > 1))) {
                --stores[room.kind];
                room.kind = RoomKind::CourierDepot;
                room.name = std::format("Courier Depot {}", ++opened);
                room.capacity = PlacesOfDepot(params.delivery, params.residents, courierDepots);
                return;
            }
        }
    };
    std::vector<Building>& standing = city.buildings;
    std::ranges::for_each(standing, [&](Building& each) { turn(each, true); });
    std::for_each(standing.rbegin(), standing.rend(), [&](Building& each) { turn(each, false); });

    std::array<std::uint32_t, kWorkplaceTypes.size()> typeCounts{};
    if (!seedTown) {
        for (Building& warehouse : MakeWarehouses(params, random, city, land, ids)) {
            for (const Room& room : warehouse.rooms) {
                jobs += room.capacity;
            }
            stand(std::move(warehouse));
        }
    }
    // The hospitals come first, one and then as many as give every
    // `kResidentsPerBed` robots a bed.
    // REQ-369
    std::uint32_t beds = 0;
    const std::uint32_t bedsWanted = std::max(1U, params.residents / kResidentsPerBed);
    while (!seedTown && (beds < bedsWanted || jobs < params.residents)) {
        Building workplace = MakeWorkplace(params, random, city, land, ids, typeCounts,
                                           beds < bedsWanted ? std::optional{BuildingStyle::Hospital} : std::nullopt);
        for (const Room& room : workplace.rooms) {
            beds += IsWard(room.kind) ? room.capacity : 0;
        }
        // A small town's hospital leaves half of the jobs to other trades.
        const std::uint32_t others = jobs;
        for (const Room& room : workplace.rooms) {
            // A venue's jobs are its staff, a shift's worth for every
            // `guestsPerWorker` places (task Z, step Z3), not its guests.
            const StaffRules* staff = FindStaffRules(room.kind);
            jobs += staff != nullptr
                        ? staff->shifts * std::max<std::uint32_t>(
                                              1, room.capacity / staff->guestsPerWorker)
                        : room.capacity;
        }
        if (workplace.style == BuildingStyle::Hospital) {
            jobs = std::max(others, std::min(jobs, params.residents / 2));
        }
        measure();
        stand(std::move(workplace));
    }

    // The cinemas and theaters (task S8c): venue buildings on lots of their
    // own, a pair for every 2500 residents and at least one of each. Drawn
    // after the workplaces, so no earlier draw moves.
    // REQ-151
    if (!seedTown) {
        const std::uint32_t pairs = std::max<std::uint32_t>(1, params.residents / static_cast<std::uint32_t>(params.city.residentsPerVenue));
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
    // of X8): from a 5 x 5 grid, the least with a
    // street all round the square's neighbours (REQ-302), again from the same seed on a bigger grid
    // whenever the land runs out. Frontage grows with the square of the size,
    // so the next size is the size times sqrt(1 / progress), at least one more
    // and at most double.
    constexpr std::uint32_t kFirstGridSize = 5;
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
