// ValidateWorldState: checks a loaded or running world for broken invariants.

#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/World.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include "Names.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

#include "WorldInternal.hpp"

namespace mechapunk::sim {

// The guideway's own checks - its segments' ends and lengths, its crossings,
// platforms and the saved lines' cycles - live in ValidationGuideway.cpp next
// to the guideway they read: `ValidateWorldState` calls `ValidateGuideway`
// (declared in TrackLaying.hpp) on the city below, as before.

std::expected<void, std::string> ValidateWorldState(const WorldState& state) {
    const auto fail = [](std::string message) {
        return std::unexpected(std::move(message));
    };
    if (auto settings = ValidateSettings(state.settings); !settings) {
        return fail(std::move(settings.error()));
    }
    const City& city = state.city;
    if (city.nodes.empty()) {
        return fail("The city has no street nodes");
    }
    for (std::size_t index = 0; index < city.nodes.size(); ++index) {
        if (city.nodes[index].id.value != index) {
            return fail(std::format("Street node {} has id {}", index,
                                    city.nodes[index].id.value));
        }
    }
    const auto nodeCount = city.nodes.size();
    for (const CityEdge& edge : city.edges) {
        if (edge.from.value >= nodeCount || edge.to.value >= nodeCount ||
            edge.lengthMeters == 0) {
            return fail(std::format("Invalid street {} -> {}",
                                    edge.from.value, edge.to.value));
        }
    }

    // The centre first: the city's land below is read off its corners.
    // REQ-302
    if (auto centre = ValidateCentre(city); !centre) {
        return centre;
    }
    // City Hall owns the civic buildings, room by room, for good.
    // REQ-304
    for (const Building& building : city.buildings) {
        const bool owned = building.kind != BuildingKind::Civic ||
                           std::ranges::all_of(building.rooms, [&](const Room& room) {
                               const auto owner = std::ranges::find(state.economy.organizations, room.owner,
                                                                    &Organization::id);
                               return owner != state.economy.organizations.end() &&
                                      owner->kind == OrganizationKind::Government;
                           });
        if (!owned) {
            return fail(std::format("'{}' has a room City Hall does not own", building.name));
        }
    }

    // Every id is unique across buildings, rooms and robots.
    std::unordered_set<std::uint64_t> ids;
    const auto claim = [&](EntityId id) {
        return id.IsValid() && id.value < state.ids.next &&
               ids.insert(id.value).second;
    };
    EntityId previous;
    for (const Building& building : city.buildings) {
        if (!claim(building.id) || building.id <= previous) {
            return fail(std::format("Building '{}' has an invalid, repeated "
                                    "or out-of-order id {}",
                                    building.name, building.id.value));
        }
        previous = building.id;
        if (building.entrance.value >= nodeCount || building.floors == 0) {
            return fail(std::format("Building '{}' has no valid entrance or "
                                    "floors",
                                    building.name));
        }
        // The lot stands within the range its shell and plan accept (task
        // S4a; task X, D4 of X8): `LotFor` picks it so, and a save that
        // breaks that is broken.
        // REQ-121
        // REQ-172
        const LotRange range = LotRangeOf(building);
        if (building.lotWidth < range.minWidth || building.lotWidth > range.maxWidth ||
            building.lotDepth < range.minDepth || building.lotDepth > range.maxDepth) {
            return fail(std::format(
                "Building '{}' has a lot of {} x {} m, under its style's "
                "{} x {} m least or over its {} x {} m most",
                building.name, building.lotWidth, building.lotDepth,
                range.minWidth, range.minDepth, range.maxWidth, range.maxDepth));
        }
        // Metro depots (workplaces whose rooms are all crew rooms) carry no
        // building-level shift by design; their staff follow room-kind rules,
        // so the workplace shift checks don't apply to them.
        if ((building.kind == BuildingKind::Workplace || building.style == BuildingStyle::CityHall) &&
            std::any_of(building.rooms.begin(), building.rooms.end(),
                        [](const Room& room) {
                            return room.kind != RoomKind::CrewRoom;
                        }) &&
            (building.shift.startMinute >= kMinutesPerDay ||
             building.shift.lengthMinutes == 0 ||
             building.shift.lengthMinutes >= kMinutesPerDay ||
             building.shift.handsNeeded > 2)) {
            return fail(std::format("Building '{}' has an invalid shift",
                                    building.name));
        }
        EntityId previousRoom;
        for (const Room& room : building.rooms) {
            if (!claim(room.id) || room.id <= previousRoom) {
                return fail(std::format("Room '{}' in '{}' has an invalid, "
                                        "repeated or out-of-order id {}",
                                        room.name, building.name,
                                        room.id.value));
            }
            previousRoom = room.id;
            // Every room holds someone - except an empty unit, the shopfront
            // bay no store took (task S5b), which stands for its capacity of
            // none until a venue opens in it.
            if (room.floor >= building.floors ||
                (room.capacity == 0 && room.kind != RoomKind::VacantStore)) {
                return fail(std::format("Room '{}' in '{}' has an invalid "
                                        "floor or capacity",
                                        room.name, building.name));
            }
        }
    }

    // Frontages (task X, step X7c3): every building stands on an edge of
    // the city, and its lot stands on no street and on no other building's
    // lot. The land is rebuilt from the saved city - every edge as a street
    // rectangle, each frontage's lot taken in turn - so `Fits` fails a lot
    // that stands on a street or on an earlier lot, and `LotRect` throws for
    // a frontage that is no edge of the city.
    // REQ-169
    try {
        LandMap land(city);
        for (const Building& building : city.buildings) {
            if (!building.frontage.IsSet()) {
                return fail(std::format("Building '{}' has no frontage",
                                        building.name));
            }
            const LandRect lot =
                LotRect(city, building.frontage, building.lotWidth,
                        building.lotDepth);
            if (!land.Fits(lot)) {
                return fail(std::format(
                    "Building '{}' stands on a street or on another "
                    "building's lot",
                    building.name));
            }
            land.Take(lot);
        }
    } catch (const std::invalid_argument&) {
        return fail("A building's frontage does not stand on an "
                    "axis-aligned street of the city");
    }

    std::unordered_set<std::uint32_t> stationNodes;
    for (const Station& station : city.stations) {
        if (station.node.value >= nodeCount ||
            !stationNodes.insert(station.node.value).second) {
            return fail(std::format("Station '{}' is not at a street node of its own",
                                    station.name));
        }
    }

    RoutePlanner routes(city);
    if (!city.buildings.empty()) {
        const NodeId origin = city.buildings.front().entrance;
        for (const Building& building : city.buildings) {
            if (!routes.DistanceMeters(origin, building.entrance)) {
                return fail(std::format("Building '{}' cannot be reached",
                                        building.name));
            }
        }
    }

    const RoomIndex rooms(city);
    std::unordered_map<std::uint64_t, std::uint32_t> occupants;
    const auto roomOfKind = [&](EntityId id,
                                RoomKind kind) -> const Room* {
        const auto found = rooms.Find(id);
        return found && found->room->kind == kind ? found->room : nullptr;
    };
    previous = EntityId{};
    for (const Robot& robot : state.robots) {
        if (!claim(robot.id) || robot.id <= previous) {
            return fail(std::format("Robot '{}' has an invalid, repeated or "
                                    "out-of-order id {}",
                                    robot.name, robot.id.value));
        }
        previous = robot.id;
        if (auto fit = ValidateRobotItself(robot); !fit) {
            return fit;
        }
        const Room* apartment = roomOfKind(robot.apartment, RoomKind::Apartment);
        // A job at a workspace, or on a venue's staff.
        const auto job = rooms.Find(robot.workspace);
        const Room* workspace = job && JobsAt(*job->room) > 0 ? job->room : nullptr;
        if (apartment == nullptr ||
            (robot.workspace.IsValid() && workspace == nullptr)) {
            return fail(std::format("Robot '{}' has no valid apartment or "
                                    "workspace",
                                    robot.name));
        }
        if (++occupants[apartment->id.value] > apartment->capacity ||
            (workspace != nullptr &&
             ++occupants[workspace->id.value] > JobsAt(*workspace))) {
            return fail(std::format("Robot '{}' exceeds the capacity of its "
                                    "apartment or workspace",
                                    robot.name));
        }
        const auto location = rooms.Find(robot.location);
        if (!location) {
            return fail(std::format("Robot '{}' is in a missing room",
                                    robot.name));
        }
        // REQ-325
        const bool courier = job && job->room->kind == RoomKind::CourierDepot;
        const bool consistent = [&] {
            switch (robot.activity) {
                case RobotActivity::Resting:
                    return robot.location == robot.apartment;
                case RobotActivity::Working:
                    // At work, or an officer looking round a venue.
                    return robot.workspace.IsValid() &&
                           (robot.location == robot.workspace ||
                            (robot.patrol.IsValid() && robot.location == robot.patrol &&
                             (IsVenue(location->room->kind) || courier)));
                case RobotActivity::Visiting:
                    return CanVisit(location->room->kind);
                case RobotActivity::Walking:
                    // The metro part of the walk lives in the steps `ValidateRoutes`
                    // checks below - it refuses a walking robot that has none, and
                    // one whose steps do not span exactly this walk - so what is left
                    // here is that the walk ends at a room the city has and spans
                    // its minutes in the right order.
                    return rooms.Find(robot.destination).has_value() &&
                           robot.departedAt <= robot.nextActionAt;
            }
            return false;
        }();
        if (robot.patrol.IsValid()) {
            const bool walking = robot.activity == RobotActivity::Walking &&
                                 robot.destination == robot.patrol;
            const bool there = robot.activity == RobotActivity::Working &&
                               robot.location == robot.patrol;
            if (!job || (job->room->kind != RoomKind::PoliceStation && !courier) ||
                (!walking && !there)) {
                return fail(std::format("Robot '{}' is out on the clock without being an officer or courier on its way",
                                        robot.name));
            }
        }
        if (!consistent) {
            return fail(std::format("Robot '{}' is in a room that does not "
                                    "match what it is doing",
                                    robot.name));
        }
    }
    if (state.weather.rain > kMaxRain) {
        return fail("The rain is out of range");
    }
    if (auto economy = ValidateEconomy(state); !economy) {
        return economy;
    }
    // The gangs, the chronicle and the projects (ValidationRecords.cpp).
    if (auto records = ValidateRecords(state); !records) {
        return records;
    }
    // The guideway and the lines the metro runs on, checked last of the city's
    // state: their platforms name stations, so those must exist first.
    if (auto tracks = ValidateGuideway(city); !tracks) {
        return fail(std::move(tracks.error()));
    }
    // The steps of the walks the robots are in the middle of, checked after the
    // track they name: a ride step counts a run of a line's service day.
    if (auto steps = ValidateRoutes(state); !steps) {
        return fail(std::move(steps.error()));
    }
    // REQ-279
    // REQ-309
    if (auto newcomers = ValidateNewcomers(state); !newcomers) {
        return newcomers;
    }
    if (auto music = ValidatePerformance(state); !music) {
        return music;
    }
    if (auto trade = ValidateTrade(state); !trade) {
        return trade;
    }
    if (auto items = ValidateItems(state); !items) {
        return items;
    }
    return ValidateSocial(state);
}

}  // namespace mechapunk::sim
