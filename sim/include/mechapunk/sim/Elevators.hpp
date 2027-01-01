#pragma once

// REQ-081, REQ-355
// A building's elevators. A building of at least `minFloors` floors has one
// car, or two from `floorsPerCar` + 1 floors up. A car stands where it was left
// until somebody calls it. It goes on the way it is going as long as anyone on
// board or waiting ahead needs it, takes those who go its way, and then turns
// round; its doors stand open `stopSeconds` where somebody gets in or out.
//
// The cars are saved (`Lift`); who waits and who rides is read from the steps
// of the robots' routes, so nothing else has to be.

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Route.hpp"

namespace mechapunk::sim {

struct Robot;
struct NavSettings;

// The numbers the cars depend on (the `nav.*` settings).
struct ElevatorRules {
    std::uint32_t minFloors{4};
    std::uint32_t floorsPerCar{10};
    std::uint32_t places{8};
    std::uint32_t floorsPerMinute{20};
    std::uint32_t stopSeconds{6};
    std::uint32_t lobbySeconds{30};
    std::uint32_t hallSeconds{6};
};

// The rules a world's `nav` settings give.
[[nodiscard]] ElevatorRules RulesOf(const NavSettings& nav) noexcept;

// How many cars a building of `floors` floors has: none below `minFloors`,
// one up to `floorsPerCar`, else two.
[[nodiscard]] std::uint32_t CarsOf(std::uint32_t floors,
                                   const ElevatorRules& rules) noexcept;

// Minutes one car takes from the ground floor to the top and back, stopping at
// every floor: as long as anyone waits for a car that has just left and is
// called everywhere.
[[nodiscard]] double CycleMinutes(std::uint32_t floors,
                                  const ElevatorRules& rules) noexcept;

// Minutes from the start of an elevator step until the robot is at the doors and
// calls.
[[nodiscard]] double ReachMinutes(const RouteStep& step, const ElevatorRules& rules) noexcept;

// What a trip reckons with, walking to the doors, waiting and riding `apart` floors: in the worst
// case, by which it is planned, and as it usually is, by which a robot chooses
// between the elevator and the stairs, which are as far.
struct LiftMinutes {
    double worst{};
    double usual{};
};
[[nodiscard]] LiftMinutes LiftMinutesFor(std::uint32_t floors, std::uint32_t apart,
                                         const ElevatorRules& rules) noexcept;

enum class LiftState : std::uint8_t {
    Idle,      // Doors shut, nobody needs it.
    Standing,  // Doors open until `at`.
    Moving,    // Reaches `floor` at `at`.
};

// What a car did, for the view: it moved between two floors, or stood with its
// doors open where they are the same. Between two legs it stood idle.
struct LiftLeg {
    double starts{};
    double ends{};
    std::uint32_t from{};
    std::uint32_t to{};

    bool operator==(const LiftLeg&) const = default;
};

// A car as it is saved. One that never moved is not: it stands idle on the
// ground floor.
struct Lift {
    EntityId building{};
    std::uint32_t car{};
    std::uint32_t floor{};
    std::int32_t heading{};  // +1 up, -1 down, 0 neither.
    LiftState state{LiftState::Idle};
    double at{};
    // Those of this minute and of the one it has been run ahead.
    std::vector<LiftLeg> legs;

    bool operator==(const Lift&) const = default;
};

// Where a car is at `time`, in floors above the ground floor, fractional while
// it moves.
[[nodiscard]] double CarFloorAt(const Lift& lift, double time) noexcept;

class Elevators {
public:
    // Told that the robot's elevator step at the index ends at another minute
    // than `planned`: it got out, or it waits longer than it reckoned with.
    // The rest of its route is up to the listener.
    using Ended = std::function<void(Robot& robot, std::size_t step, double planned)>;

    // Whoever waits or rides after `tick` was simulated, from the routes.
    void Rebuild(const std::vector<Robot>& robots, const ElevatorRules& rules, Tick tick);

    // The robot set off or changed its plans: its elevator steps to come are
    // the calls it will make.
    void Expect(const Robot& robot, const ElevatorRules& rules);

    // Runs the cars through the minute after `tick`. Every call of it is known
    // by then, since a robot calls no earlier than it sets off. `robots` are
    // sorted by id, `lifts` by building and car.
    void Run(std::vector<Lift>& lifts, std::vector<Robot>& robots, const City& city,
             const ElevatorRules& rules, Tick tick, const Ended& ended);

    // Forgets the cars of buildings that are gone and of floors that are.
    static void Tidy(std::vector<Lift>& lifts, const City& city, const ElevatorRules& rules);

    // Those who wait for a car or ride in one.
    [[nodiscard]] std::size_t Riders() const noexcept;

private:
    // When, who and where.
    struct Call {
        double at{};
        std::uint64_t robot{};
        std::uint64_t building{};
        double starts{};  // Of its step, by which that is found again.
        auto operator<=>(const Call&) const = default;
    };
    struct Rider {
        double called{};
        double starts{};
        std::uint64_t robot{};
        std::uint32_t from{};
        std::uint32_t to{};
        std::uint32_t car{};
        std::uint32_t place{};
        bool aboard{};
    };
    struct Bank;  // One building's cars for a minute (Elevators.cpp).

    std::set<Call> calls_;
    std::map<std::uint64_t, std::vector<Rider>> riders_;  // By building, as they called.
};

}  // namespace mechapunk::sim
