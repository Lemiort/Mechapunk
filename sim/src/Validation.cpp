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
#include "mechapunk/sim/architect/BuildingPlan.hpp"

#include "WorldInternal.hpp"

namespace mechapunk::sim {

// A part's condition is counted from 0 (destroyed) to whole, and whole is
// what a new part starts at (Body.hpp). The bound is the scale of the number,
// not a knob, so it is not a setting.
constexpr std::int32_t kMaxPartCondition = 1000;

// The five parts in the order `Body::parts` keeps them, which is the order of
// the enum (Body.hpp) and the order of the names the save writes for them
// (Save.cpp), so a message can name the part it found broken.
constexpr std::string_view kPartNames[] = {"head", "torso", "leftHand",
                                           "rightHand", "legs"};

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
        // The lot stands within the style's rules and the corner's room
        // (task S4a): `LotFor` picks it so, and a save that breaks that
        // is broken.
        const StyleRules& rules = RulesOf(PlanStyleOf(building));
        // A style whose least is past the corner (a mall, a hospital) stands
        // at its least, so its bound is that least (task S8b).
        const auto widest = std::max(kLotCornerMeters, static_cast<std::uint32_t>(rules.minWidth));
        const auto deepest = std::max(kLotCornerMeters, static_cast<std::uint32_t>(rules.minDepth));
        if (building.lotWidth < static_cast<std::uint32_t>(rules.minWidth) ||
            building.lotWidth > widest ||
            building.lotDepth < static_cast<std::uint32_t>(rules.minDepth) ||
            building.lotDepth > deepest) {
            return fail(std::format(
                "Building '{}' has a lot of {} x {} m, under its style's "
                "{} x {} m least or over the corner's {} m",
                building.name, building.lotWidth, building.lotDepth,
                rules.minWidth, rules.minDepth, kLotCornerMeters));
        }
        // Metro depots (workplaces whose rooms are all crew rooms) carry no
        // building-level shift by design; their staff follow room-kind rules,
        // so the workplace shift checks don't apply to them.
        if (building.kind == BuildingKind::Workplace &&
            std::any_of(building.rooms.begin(), building.rooms.end(),
                        [](const Room& room) {
                            return room.kind != RoomKind::CrewRoom;
                        }) &&
            (building.shift.startMinute >= kMinutesPerDay ||
             building.shift.lengthMinutes == 0 ||
             building.shift.lengthMinutes >= kMinutesPerDay ||
             building.shift.handsNeeded > 2)) {
            return fail(std::format("Workplace '{}' has an invalid shift",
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

    // Frontages (task X, step X4): every building whose frontage is set
    // stands on an edge of the city, and its lot stands on no street and on
    // no other building's lot. The land is rebuilt from the saved city -
    // every edge as a street rectangle, each frontage's lot taken in turn -
    // so `Fits` fails a lot that stands on a street or on an earlier lot,
    // and `LotRect` throws for a frontage that is no edge of the city.
    const bool anyFrontage =
        std::any_of(city.buildings.begin(), city.buildings.end(),
                    [](const Building& building) {
                        return building.frontage.IsSet();
                    });
    if (anyFrontage) {
        try {
            LandMap land(city);
            for (const Building& building : city.buildings) {
                if (!building.frontage.IsSet()) {
                    continue;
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
    }

    // Free plots: out of `kCornersPerNode` corners per node, those no
    // building of that node stands on. Construction raises a building on a
    // plot, so a plot a building already occupies would put two buildings
    // on one corner; the list names each free corner once, sorted by node
    // and then corner.
    std::vector<std::uint32_t> taken(nodeCount, 0);
    for (const Building& building : city.buildings) {
        ++taken.at(building.entrance.value);
    }
    std::uint64_t previousPlotKey = 0;
    bool firstPlot = true;
    for (const CityLot& lot : city.lots) {
        const std::uint64_t key =
            (static_cast<std::uint64_t>(lot.node.value) * kCornersPerNode) +
            lot.corner;
        if (lot.node.value >= nodeCount || lot.corner >= kCornersPerNode ||
            lot.corner < taken.at(static_cast<std::size_t>(lot.node.value)) ||
            (!firstPlot && key <= previousPlotKey)) {
            return fail(std::format("Free plot corner {} of node {} is not a "
                                    "free corner of its node, or is out of order",
                                    lot.corner, lot.node.value));
        }
        previousPlotKey = key;
        firstPlot = false;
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
        // At least one working day a week.
        constexpr std::uint32_t kWholeWeek = (1U << kDaysPerWeek) - 1;
        if ((robot.daysOff & kWholeWeek) == kWholeWeek ||
            robot.daysOff > kWholeWeek) {
            return fail(std::format("Robot '{}' has invalid days off",
                                    robot.name));
        }
        const Room* apartment = roomOfKind(robot.apartment, RoomKind::Apartment);
        // A job at a workspace, or on a venue's staff.
        const auto job = rooms.Find(robot.workspace);
        const Room* workspace = job && JobsAt(*job->room) > 0 ? job->room : nullptr;
        if (apartment == nullptr ||
            (robot.workspace.IsValid() && workspace == nullptr) ||
            robot.jobLevel > kMaxJobLevel) {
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
        const bool consistent = [&] {
            switch (robot.activity) {
                case RobotActivity::Resting:
                    return robot.location == robot.apartment;
                case RobotActivity::Working:
                    // At work, or an officer looking round a venue.
                    return robot.workspace.IsValid() &&
                           (robot.location == robot.workspace ||
                            (robot.patrol.IsValid() && robot.location == robot.patrol &&
                             IsVenue(location->room->kind)));
                case RobotActivity::Visiting:
                    return IsVenue(location->room->kind);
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
            const auto station = rooms.Find(robot.workspace);
            const bool walking = robot.activity == RobotActivity::Walking &&
                                 robot.destination == robot.patrol;
            const bool there = robot.activity == RobotActivity::Working &&
                               robot.location == robot.patrol;
            if (!station || station->room->kind != RoomKind::PoliceStation ||
                (!walking && !there)) {
                return fail(std::format("Robot '{}' patrols without being an officer on it",
                                        robot.name));
            }
        }
        if (!consistent) {
            return fail(std::format("Robot '{}' is in a room that does not "
                                    "match what it is doing",
                                    robot.name));
        }
        const auto inRange = [](std::int32_t need) {
            return need >= 0 && need <= Needs::kMax;
        };
        if (!inRange(robot.needs.charge) || !inRange(robot.needs.condition) ||
            !inRange(robot.needs.social) || !inRange(robot.needs.fun) ||
            robot.credits < 0 || robot.rentOwed < 0 || robot.wear < 0 ||
            robot.wear > kMaxWear) {
            return fail(std::format("Robot '{}' has needs or credits out of "
                                    "range",
                                    robot.name));
        }
        // The body (task L, steps L2a and L2b): five parts, each with a condition
        // between destroyed and whole, and a part that is lost has no condition
        // left. The head and the torso are never lost, because a robot without
        // one is scrapped instead of saved (step L3b), so a save that marks one
        // of them lost contradicts itself. Hands and legs can be lost: that is
        // what replaces them, step L12. The hand a robot works with is one of
        // its two hands. The cap of step L2b is the rule here: the head and the
        // torso are never in better condition than the robot's lasting damage
        // allows, `kMaxWear - wear` (the `CapBody` of Body.hpp, which step L3a
        // calls wherever wear grows). Hands and legs are not capped, because
        // step L12 replaces them outright.
        // The wear range is checked above, yet `max(0, ...)` stays: the fight in
        // Gangs.cpp adds 20 to a fighter's wear without clamping it to
        // `kMaxWear`, so a state can carry a worse wear than this file assumes
        // (task L6 makes that fight a setting), and the cap of such a robot is
        // simply 0 rather than a negative number the parts could never reach.
        const auto partCap = std::max(0, kMaxWear - robot.wear);
        for (std::size_t index = 0; index < robot.body.parts.size(); ++index) {
            const PartState& part = robot.body.parts[index];
            if (part.condition < 0 || part.condition > kMaxPartCondition) {
                return fail(std::format("Robot '{}' has a {} in condition {}, "
                                        "outside 0 to {}",
                                        robot.name, kPartNames[index],
                                        part.condition, kMaxPartCondition));
            }
            if (part.lost && part.condition != 0) {
                return fail(std::format("Robot '{}' has lost its {}, which still "
                                        "has condition {}",
                                        robot.name, kPartNames[index],
                                        part.condition));
            }
            if (index < 2 && part.lost) {  // Head and torso, in enum order.
                return fail(std::format("Robot '{}' has lost its {}, which a robot "
                                        "cannot live without",
                                        robot.name, kPartNames[index]));
            }
            // Step L2b: a basic part cannot be healthier than the wear says.
            if (index < 2 && part.condition > partCap) {
                return fail(std::format("Robot '{}' has a {} in condition {}, above "
                                        "the {} its wear {} allows",
                                        robot.name, kPartNames[index], part.condition,
                                        partCap, robot.wear));
            }
        }
        // A hand that breaks while it holds something keeps holding it until the
        // robot puts it down, so the rule counts the hands a robot still has,
        // not the ones that work (FreeHands counts those).
        const auto hands = static_cast<std::size_t>(
            !Part(robot.body, BodyPart::LeftHand).lost + !Part(robot.body, BodyPart::RightHand).lost);
        if (robot.held.size() > hands) {
            return fail(std::format("Robot '{}' holds {} items with {} hands", robot.name,
                                    robot.held.size(), hands));
        }
        if (robot.body.dominantHand != BodyPart::LeftHand &&
            robot.body.dominantHand != BodyPart::RightHand) {
            return fail(std::format("Robot '{}' works with a hand that is neither "
                                    "its left nor its right",
                                    robot.name));
        }
    }
    if (state.weather.rain > kMaxRain) {
        return fail("The rain is out of range");
    }
    if (auto economy = ValidateEconomy(state); !economy) {
        return economy;
    }
    // Gangs sorted by unique id, relations sorted and valid.
    auto& gangs = state.gangs;
    for (std::size_t i = 0; i < gangs.size(); ++i) {
        if (!gangs[i].id.IsValid() ||
            (i > 0 && gangs[i].id <= gangs[i - 1].id)) {
            return fail(std::format("Gang '{}' has an invalid or repeated id",
                                    gangs[i].name));
        }
    }
    // Gang relations: sorted, no self-reference, point to existing gangs.
    for (const Gang& gang : gangs) {
        if (!gang.relations.empty()) {
            for (std::size_t j = 1; j < gang.relations.size(); ++j) {
                if (gang.relations[j].gang <= gang.relations[j - 1].gang) {
                    return fail(std::format(
                        "Gang '{}' has unordered relations", gang.name));
                }
            }
        }
        for (const GangRelation& rel : gang.relations) {
            if (rel.gang == gang.id || !std::any_of(gangs.begin(), gangs.end(),
                    [&](const Gang& each) { return each.id == rel.gang; })) {
                return fail(std::format(
                    "Gang '{}' has an invalid relation to {}",
                    gang.name, rel.gang.value));
            }
        }
    }
    // Robots' gangs exist; gang turfs are habitat buildings or none.
    for (const Robot& robot : state.robots) {
        if (robot.gang.IsValid() && !std::any_of(gangs.begin(), gangs.end(),
                [&](const Gang& each) { return each.id == robot.gang; })) {
            return fail(std::format("Robot '{}' references a missing gang {}",
                                    robot.name, robot.gang.value));
        }
    }
    for (const Gang& gang : gangs) {
        if (gang.turf.IsValid()) {
            bool found = false;
            for (const Building& building : state.city.buildings) {
                if (building.id == gang.turf && building.kind == BuildingKind::Habitat) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                return fail(std::format("Gang '{}' turf is not a habitat",
                                        gang.name));
            }
        }
    }
    // The chronicle: oldest first, never longer than the game keeps. Entries
    // are not checked against the robots and rooms they name: an entry about
    // a scrapped robot outlives that robot on purpose.
    if (state.chronicle.size() > kChronicleCap) {
        return fail(std::format("The chronicle holds {} entries, more than {}",
                                state.chronicle.size(), kChronicleCap));
    }
    for (std::size_t i = 1; i < state.chronicle.size(); ++i) {
        if (state.chronicle[i].tick < state.chronicle[i - 1].tick) {
            return fail(std::format("The chronicle's entry {} is older than {}",
                                    i, i - 1));
        }
    }
    // Projects: the buildings going up, sorted by building id. Unlike the
    // chronicle's ids, a project's building and owner must exist: the
    // building stands on its lot from the night the project starts, and
    // its owner pays the supplies the site costs every night; no project
    // can have finished more floors than its building has, and a site
    // cannot have paid a negative number of credits for its supplies.
    {
        EntityId previousProject;
        for (const Project& project : state.projects) {
            if (!project.building.IsValid() ||
                (previousProject.IsValid() && project.building <= previousProject)) {
                return fail(std::format("Project on building {} is invalid, "
                                        "repeated or out of order",
                                        project.building.value));
            }
            previousProject = project.building;
            const auto building = std::ranges::find_if(
                city.buildings, [&](const Building& each) {
                    return each.id == project.building;
                });
            if (building == city.buildings.end()) {
                return fail(std::format("Project names building {}, which the "
                                        "city does not have",
                                        project.building.value));
            }
            if (!std::ranges::any_of(state.economy.organizations,
                                     [&](const Organization& each) {
                                         return each.id == project.owner;
                                     })) {
                return fail(std::format("Project on building {} has no "
                                        "organization to pay for it",
                                        project.building.value));
            }
            if (project.floorsDone > building->floors) {
                return fail(std::format("Project on building {} has {} floors "
                                        "done of its {} floors",
                                        project.building.value,
                                        project.floorsDone,
                                        building->floors));
            }
            if (project.costSoFar < 0) {
                return fail(std::format("Project on building {} has paid {} "
                                        "credits for its supplies",
                                        project.building.value,
                                        project.costSoFar));
            }
        }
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
    return ValidateSocial(state);
}

}  // namespace mechapunk::sim
