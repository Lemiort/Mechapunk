// The steps of a robot's trip are saved with the robot, so a load refuses a
// robot whose steps could not be the walk it is in the middle of (task O,
// step O3b): the steps must join up from the minute the robot left to the minute
// it next acts, and every one of them must name something the city has. The
// save is the game's own, of a city run until somebody is on the way somewhere,
// with one thing changed about that one robot.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <expected>
#include <functional>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <glaze/glaze.hpp>

#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

// Nobody is found: what `FindWalker` answers when the city has no such robot,
// and `IndexOfKind` when a route holds no step of that kind.
constexpr std::size_t kNobody = std::numeric_limits<std::size_t>::max();

// A route with a step of `kind` in it, and which step that is: the save writes
// the steps in the order a trip walks them, so a test names one by what it
// does - the street step walks a block, the stairs step climbs floors, the ride
// step runs a train.
bool HasStepOf(const sim::Robot& robot, sim::StepKind kind) {
    return std::ranges::any_of(robot.route, [&](const sim::RouteStep& step) {
        return step.kind == kind;
    });
}

std::size_t IndexOfKind(const std::vector<sim::RouteStep>& route,
                        sim::StepKind kind) {
    for (std::size_t index = 0; index != route.size(); ++index) {
        if (route[index].kind == kind) {
            return index;
        }
    }
    return kNobody;
}

// The kinds of robot the tests of a route need, because they are only worth
// testing on a city that really has one: a robot on its feet and not on a train,
// so its steps name no ride; one that both climbs its building and walks a
// street, which is what the stairs and street steps of a route need;
// one that set off from the home it stands in, so the test can write it resting
// again without contradicting where it is; and one riding the metro, whose steps
// are the only ones to name a line, a run of that line's service day, a
// platform and two of its stops.
bool WalksOnFoot(const sim::Robot& robot) {
    return robot.activity == sim::RobotActivity::Walking &&
           !robot.route.empty() && !HasStepOf(robot, sim::StepKind::Ride);
}

bool WalksAcrossTheCity(const sim::Robot& robot) {
    return WalksOnFoot(robot) && HasStepOf(robot, sim::StepKind::Stairs) &&
           HasStepOf(robot, sim::StepKind::Street);
}

bool WalksFromHome(const sim::Robot& robot) {
    return WalksOnFoot(robot) && robot.location == robot.apartment &&
           !robot.patrol.IsValid();
}

bool RidesTheMetro(const sim::Robot& robot) {
    return robot.activity == sim::RobotActivity::Walking &&
           !robot.route.empty() && HasStepOf(robot, sim::StepKind::Ride);
}

// Which robot of a run city a test of the route is about, or `kNobody`.
std::size_t FindWalker(const sim::World& city,
                       const std::function<bool(const sim::Robot&)>& wanted) {
    const sim::WorldState& state = city.State();
    for (std::size_t index = 0; index != state.robots.size(); ++index) {
        if (wanted(state.robots[index])) {
            return index;
        }
    }
    return kNobody;
}

// A city of `robots` robots run for up to eight days until it has such a robot:
// steps are saved only for a robot in the middle of a trip, and a metro route
// only where the city runs trains.
sim::World WalkedCity(std::uint32_t robots,
                      const std::function<bool(const sim::Robot&)>& wanted) {
    sim::World city = sim::World::Generate({.seed = 3, .robots = robots});
    // Looked at four times a day: a walk is short, and few robots are on their
    // way at any one minute.
    for (std::uint32_t quarter = 0; quarter != 8 * 4; ++quarter) {
        city.RunFor(sim::kMinutesPerDay / 4);
        if (FindWalker(city, wanted) != kNobody) {
            return city;
        }
    }
    return city;
}

// The save of such a city, with `edit` applied to the saved robot `robot` -
// its steps, the minutes of its walk, what it is doing - and nothing else
// touched, so a refusal can only be about that robot's trip.
std::string EditRobot(const sim::World& city, std::size_t robot,
                      std::function<void(sim::SaveDocument&)> edit) {
    auto json = sim::SerializeWorld(city.State());
    EXPECT_TRUE(json.has_value());
    sim::SaveDocument document;
    EXPECT_FALSE(glz::read_json(document, json.value_or("")));
    edit(document["world"]["robots"][std::uint64_t{robot}]);
    return glz::write_json(document).value_or("");
}

// Reads such a save back: the load must refuse it, naming both the robot and
// the rule its steps broke.
void RejectsRoute(const sim::World& city, std::size_t robot,
                  const std::string& json, std::string_view reason) {
    auto state = sim::DeserializeWorld(json);
    ASSERT_TRUE(state.has_value()) << state.error();
    auto world = sim::World::FromState(std::move(*state));
    if (world) {
        ADD_FAILURE() << "the load accepted a route broken as " << reason;
        return;
    }
    EXPECT_NE(world.error().find(city.State().robots[robot].name), std::string::npos)
        << world.error();
    EXPECT_NE(world.error().find(reason), std::string::npos) << world.error();
}

// Reads such a save back and expects it: the rules broken below must not
// refuse the steps the game writes itself.
void AcceptsRoute(const std::string& json) {
    auto state = sim::DeserializeWorld(json);
    ASSERT_TRUE(state.has_value()) << state.error();
    auto world = sim::World::FromState(std::move(*state));
    if (!world) {
        ADD_FAILURE() << world.error();
    }
}

}  // namespace

// A route that is not the walk its robot is in the middle of: no steps at all,
// steps that jump, steps of another minute than the robot's own.

// REQ-079
TEST(ValidationRoutes, RejectsARouteThatIsNotTheWalk) {
    const sim::World city = WalkedCity(300, WalksAcrossTheCity);
    const std::size_t walker = FindWalker(city, WalksAcrossTheCity);
    ASSERT_NE(walker, kNobody) << "nobody crossed the city on foot in eight days";
    const sim::Robot& robot = city.State().robots[walker];
    ASSERT_FALSE(robot.route.empty());
    const std::size_t street = IndexOfKind(robot.route, sim::StepKind::Street);
    ASSERT_NE(street, kNobody);
    const sim::Tick left = robot.departedAt;
    const sim::Tick next = robot.nextActionAt;

    // A robot that has set off has decided where it is going: no steps at all.
    RejectsRoute(city, walker,
                 EditRobot(city, walker, [](sim::SaveDocument& saved) {
                     saved["route"].get_array().clear();
                 }),
                 "is walking with no steps to walk");
    // Steps that jump: the walk's street step pulled out, so the step after it
    // no longer begins where the one before it ended.
    RejectsRoute(city, walker,
                 EditRobot(city, walker, [=](sim::SaveDocument& saved) {
                     auto& steps = saved["route"].get_array();
                     steps.erase(steps.begin() +
                                 static_cast<std::ptrdiff_t>(street));
                 }),
                 "do not start where the step before them ended");
    // Steps of another walk: begun a minute before the robot left.
    RejectsRoute(
        city, walker,
        EditRobot(city, walker, [=](sim::SaveDocument& saved) {
            saved["departedAt"] = std::uint64_t{left - 100};
        }),
        "and its steps begin at");
    // And steps that run on past the minute the robot next acts.
    RejectsRoute(
        city, walker,
        EditRobot(city, walker, [=](sim::SaveDocument& saved) {
            saved["nextActionAt"] = std::uint64_t{next + 100};
        }),
        "steps arrive at minute");
}

// A route names the city it walks: its buildings and rooms, the floors of one
// of those buildings, and the street nodes it walks between.
// REQ-079
TEST(ValidationRoutes, RejectsARouteNamingWhatTheCityDoesNotHave) {
    const sim::World city = WalkedCity(300, WalksAcrossTheCity);
    const std::size_t walker = FindWalker(city, WalksAcrossTheCity);
    ASSERT_NE(walker, kNobody) << "nobody crossed the city on foot in eight days";
    const sim::Robot& robot = city.State().robots[walker];
    ASSERT_EQ(robot.route.front().kind, sim::StepKind::Indoors)
        << "a trip that does not start in a room";
    const std::size_t stairs = IndexOfKind(robot.route, sim::StepKind::Stairs);
    const std::size_t street = IndexOfKind(robot.route, sim::StepKind::Street);
    ASSERT_NE(stairs, kNobody);
    ASSERT_NE(street, kNobody);

    RejectsRoute(city, walker,
                 EditRobot(city, walker, [](sim::SaveDocument& saved) {
                     saved["route"][0]["building"] = std::int64_t{999999};
                 }),
                 "crosses building 999999, which the city does not have");
    RejectsRoute(city, walker,
                 EditRobot(city, walker, [](sim::SaveDocument& saved) {
                     saved["route"][0]["room"] = std::int64_t{999999};
                 }),
                 "crosses room 999999, which the city does not have");
    // Floors above the building the route stands in: it climbs out of it.
    RejectsRoute(city, walker,
                 EditRobot(city, walker, [=](sim::SaveDocument& saved) {
                     saved["route"][static_cast<std::uint64_t>(stairs)]
                         ["toFloor"] = std::int64_t{9999};
                 }),
                 "to floor 9999 of a building with");
    // The same step naming a building the city does not have, as a route that
    // books an elevator car names one.
    RejectsRoute(city, walker,
                 EditRobot(city, walker, [=](sim::SaveDocument& saved) {
                     saved["route"][static_cast<std::uint64_t>(stairs)]
                         ["building"] = std::int64_t{999999};
                 }),
                 "climbs in building 999999, which the city does not have");
    // The stairs of a route with no room in it at all: every step that names a
    // building erased, so the climb has no building of the city to climb in.
    std::vector<std::size_t> rooms;
    for (std::size_t index = 0; index != robot.route.size(); ++index) {
        if (robot.route[index].kind == sim::StepKind::Indoors) {
            rooms.push_back(index);
        }
    }
    ASSERT_FALSE(rooms.empty());
    RejectsRoute(
        city, walker,
        EditRobot(city, walker, [=](sim::SaveDocument& saved) {
            // The indoor steps take time: pulling them out moves every later
            // step back by what they took, so the rest still joins up and the
            // route is only missing its rooms.
            auto& steps = saved["route"].get_array();
            double removed = 0.0;
            std::vector<std::size_t> gone(rooms);
            for (std::size_t index = 0; index != steps.size(); ++index) {
                const double starts = steps[index]["starts"].as<double>();
                const double ends = steps[index]["ends"].as<double>();
                if (std::ranges::find(gone, index) != gone.end()) {
                    removed += ends - starts;
                    continue;
                }
                steps[index]["starts"] = starts - removed;
                steps[index]["ends"] = ends - removed;
            }
            for (auto index = rooms.rbegin(); index != rooms.rend(); ++index) {
                steps.erase(steps.begin() +
                            static_cast<std::ptrdiff_t>(*index));
            }
            saved["nextActionAt"] = static_cast<std::uint64_t>(
                std::ceil(steps.back()["ends"].as<double>() - 1e-9));
        }),
        "without a building of the city to climb in");
    // A street step over a node outside the city's grid.
    RejectsRoute(city, walker,
                 EditRobot(city, walker, [=](sim::SaveDocument& saved) {
                     saved["route"][static_cast<std::uint64_t>(street)]
                         ["fromNode"] = std::int64_t{999999};
                 }),
                 "walks from node 999999 to node");
}

// The train a route rides belongs to the metro that runs now: one of the
// city's lines, one of its runs of a service day, the two stops of that run it
// boards and alights at, and the platform it waits on at one of its two ends.
// REQ-079
TEST(ValidationRoutes, RejectsARideOnTrainsTheCityDoesNotRun) {
    const sim::World city = WalkedCity(600, RidesTheMetro);
    const std::size_t rider = FindWalker(city, RidesTheMetro);
    ASSERT_NE(rider, kNobody)
        << "nobody rode the metro in eight days of a 600 robot city";
    const sim::Robot& robot = city.State().robots[rider];
    const std::size_t ride = IndexOfKind(robot.route, sim::StepKind::Ride);
    const std::size_t wait = IndexOfKind(robot.route, sim::StepKind::Wait);
    ASSERT_NE(ride, kNobody);
    ASSERT_NE(wait, kNobody) << "a trip by metro with no platform to wait on";

    RejectsRoute(city, rider,
                 EditRobot(city, rider, [=](sim::SaveDocument& saved) {
                     saved["route"][static_cast<std::uint64_t>(ride)]
                         ["line"] = std::int64_t{999999};
                 }),
                 "rides line 999999, the city has");
    RejectsRoute(city, rider,
                 EditRobot(city, rider, [=](sim::SaveDocument& saved) {
                     saved["route"][static_cast<std::uint64_t>(ride)]
                         ["run"] = std::int64_t{999999};
                 }),
                 "rides run 999999 of line");
    RejectsRoute(city, rider,
                 EditRobot(city, rider, [=](sim::SaveDocument& saved) {
                     saved["route"][static_cast<std::uint64_t>(ride)]
                         ["fromStop"] = std::int64_t{999999};
                 }),
                 "rides stop 999999 or");
    RejectsRoute(city, rider,
                 EditRobot(city, rider, [=](sim::SaveDocument& saved) {
                     saved["route"][static_cast<std::uint64_t>(wait)]
                         ["platform"] = std::int64_t{999999};
                 }),
                 "is on platform 999999, the city has");
    // A third end of a platform: it has stairs at both ends and no more.
    RejectsRoute(city, rider,
                 EditRobot(city, rider, [=](sim::SaveDocument& saved) {
                     saved["route"][static_cast<std::uint64_t>(wait)]
                         ["end"] = std::int64_t{7};
                 }),
                 "is at end 7 of platform");
}

// Steps are the record of a trip under way: `Arrive` clears them with the five
// ride fields, so a robot that is not walking keeps none.
// REQ-079
TEST(ValidationRoutes, RejectsStepsOnARobotThatIsNotWalking) {
    const sim::World city = WalkedCity(300, WalksFromHome);
    const std::size_t sitter = FindWalker(city, WalksFromHome);
    ASSERT_NE(sitter, kNobody)
        << "nobody set off from home in eight days of the test city";

    RejectsRoute(city, sitter,
                 EditRobot(city, sitter, [](sim::SaveDocument& saved) {
                     saved["activity"] = "resting";
                 }),
                 "steps of a trip it is no longer walking");
}

// None of those rules refuses the steps the game writes itself.
// REQ-079
TEST(ValidationRoutes, LoadsTheStepsTheCityWroteItself) {
    const sim::World city = WalkedCity(300, WalksAcrossTheCity);
    const std::size_t walker = FindWalker(city, WalksAcrossTheCity);
    ASSERT_NE(walker, kNobody) << "nobody crossed the city on foot in eight days";
    AcceptsRoute(EditRobot(city, walker, [](sim::SaveDocument&) {}));
}
