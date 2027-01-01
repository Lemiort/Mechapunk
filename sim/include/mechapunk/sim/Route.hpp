#pragma once

// REQ-079
// A robot's trip, cut into steps. The simulation plans the steps when the
// robot sets off and saves them with the robot; the view only follows them
// (task O). A route goes out of the robot's room to its building's core,
// down the stairs or into one of its elevators, along the streets, up a
// station's stairs at the platform end it needs, waits on that platform,
// rides a given place in a given car of a given train, in by one door and
// out by another, changes line where it has to, and goes on to the room it
// is going to. Because the simulation decides the car, the door and the
// platform end, the view, the inspector and the trains' capacity all read
// the same answer.
//
// Times are game minutes as `double`, counted from the same instant as a
// metro `Leg`'s are, so a step may start part way into a minute; the robot's
// `nextActionAt` is the last step's end rounded up, which keeps the
// simulation acting in whole minutes (rule 1).
//
// Which fields mean anything depends on `kind`; the rest stay zero, so two
// steps are equal only when the same thing happens at the same time.
// Nothing is booked here: an elevator car's places and a train car's are
// unsaved caches the simulation rebuilds from these steps, so a route is a
// record of what the robot means to do, not of who holds what.

#include <cstdint>
#include <optional>
#include <vector>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Ids.hpp"

namespace mechapunk::sim {

// How fast a robot with whole legs walks.
inline constexpr std::uint32_t kWalkingMetersPerMinute = 75;

// What a step does. A route is made of these in the order the trip needs
// them: inside the building the robot leaves (`Indoors`, then `Stairs` or
// `Elevator`), outside on the streets (`Street`), at the station and on the
// train (`StationStairs`, `Wait`, `Ride`), `Transfer` when it changes line,
// and the same steps again in reverse on the way into the room it is going
// to.
enum class StepKind : std::uint8_t {
    Indoors,
    Stairs,
    Elevator,
    Street,
    StationStairs,
    Wait,
    Ride,
    Transfer,
    Alight,  // Off an intercity train; only ever the first step.
};

// One step of a route. The fields belong to the kinds named after them; a
// field the kind does not use stays zero.
struct RouteStep {
    StepKind kind{StepKind::Indoors};

    // The minute the step starts and the minute it ends.
    double starts{};
    double ends{};

    // Indoors: across one floor of a building, between a room and its core.
    // StationStairs: the square or station it leads to (`CentreWayOut`).
    EntityId building{};  // the building that floor is in
    EntityId room{};      // the room left or entered; none for the core

    // Stairs and Elevator: the floors of the building it goes between
    // (floor 0 is the ground floor).
    std::uint32_t fromFloor{};
    std::uint32_t toFloor{};

    // Street: walking the city's street graph from one node to the next.
    NodeId fromNode{}, toNode{};

    // StationStairs and Wait: the platform the robot stands on, an index
    // into `Guideway::platforms`, and which of its two ends it uses: 0 the
    // end behind the platform's segment and 1 the end ahead along it.
    std::uint32_t platform{};
    std::uint8_t end{};
    // StationStairs: whether the robot climbs up to the platform or down
    // from it.
    bool up{};

    // Ride: the train it rides. `line` indexes `City::lines` and `run` that
    // service day's runs of the line, while `fromStop` and `toStop` index
    // the run's stops - the stop it gets in at and the stop it gets out
    // at, the same indices a metro `Leg` names. Its minutes run from the
    // doors opening at `fromStop` (kDwellMinutes before the train leaves)
    // to their shutting at `toStop` (kDwellMinutes after it arrives).
    std::uint32_t line{};
    std::uint32_t run{};
    std::uint32_t fromStop{};
    std::uint32_t toStop{};
    // Which car of that train (car 0 is the one ahead in the direction of
    // travel at `fromStop`) and which place in that car; which door of the
    // car it gets in by on the boarding platform's side, and which door it
    // leaves by on the alighting platform's side. Elevator uses the same
    // two: which of the building's one or two cars and which place in it.
    // Alight: the car, the seat and the door of the intercity train it came
    // on, `platform` its track's (0 east, 1 west) and `room` the station's hall.
    std::uint32_t car{};
    std::uint32_t place{};
    std::uint32_t door{};
    std::uint32_t alightDoor{};
    // Elevator: the minute the doors shut behind it; 0 while it waits. The car is
    // the one that took its call, and the step ends as planned until it gets out.
    // REQ-355
    double boards{};

    bool operator==(const RouteStep&) const = default;
};

// The minute the robot arrives: the last step's end rounded up to a whole
// minute, since the robot acts on whole minutes. An empty route arrives at
// minute zero.
[[nodiscard]] Tick ArrivalTick(const std::vector<RouteStep>& route);

// The step the robot is in at game minute `time`: the first step that has
// not ended by then, and the last step once the route is over, so a
// standing robot has a step to be shown on. Null for an empty route.
[[nodiscard]] const RouteStep* StepAt(const std::vector<RouteStep>& route,
                                      double time);

// True when the steps join up: each starts where the one before ended, to
// within a rounding error of a minute. An empty route and a route of one
// step join up.
[[nodiscard]] bool Continuous(const std::vector<RouteStep>& route);

// The metro part of a walk, read back from its steps: the train the robot
// first gets on and the train it leaves by, and the two minutes between the
// platform and the last arrival (task O, step O3d). A route of more than one
// ride step means a change of line, and only the two ends of the ride matter
// to a reader: how crowded the platforms look, which stations a trip goes
// between, when the robot stops being one on foot. The steps name a ride by
// line, run and stop, so `fromStop` and `toStop` are stops of a line's cycle
// and a reader that wants a station looks the stop up in the city's line -
// a stop's platform names the station it stands at. `boardsAt` is the minute
// the robot steps onto its boarding platform, where its first `Wait` step
// begins (a route that waits nowhere boards the minute its first train leaves
// with it), and `alightsAt` the minute the last ride ends. Nothing when the
// route has no ride step, which is a walk entirely on foot.
struct RideSpan {
    std::uint32_t line{};
    std::uint32_t run{};
    std::uint32_t fromStop{};
    std::uint32_t alightLine{};
    std::uint32_t alightRun{};
    std::uint32_t toStop{};
    double boardsAt{};
    double alightsAt{};
};

[[nodiscard]] std::optional<RideSpan> RideOf(const std::vector<RouteStep>& route);

}  // namespace mechapunk::sim
