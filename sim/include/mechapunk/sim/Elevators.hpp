#pragma once

// REQ-081
// A building's elevators as vehicles on a fixed timetable (task O, step O4).
// A building of at least `minFloors` floors has one car, or two from
// `floorsPerCar` + 1 floors up. A car runs all day from the ground floor to
// the top and back, stopping `stopSeconds` at every floor and moving
// `floorsPerMinute` floors a minute, so where a car is at any minute is a
// formula, like a train's. A ride is booked in one pass of a car: `places`
// riders at once between any two floors. Doors open at every floor all day,
// a sweep and not a call button.
//
// The bookings are a cache, never saved: `Rebuild` makes them again from the
// Elevator steps of the saved routes.

#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Route.hpp"

namespace mechapunk::sim {

struct Robot;
struct NavSettings;

// The five numbers the sweep depends on (the `nav.*` settings).
struct ElevatorRules {
    std::uint32_t minFloors{4};
    std::uint32_t floorsPerCar{10};
    std::uint32_t places{8};
    std::uint32_t floorsPerMinute{20};
    std::uint32_t stopSeconds{6};
};

// The rules a world's `nav` settings give.
[[nodiscard]] ElevatorRules RulesOf(const NavSettings& nav) noexcept;

// How many cars a building of `floors` floors has: none below `minFloors`,
// one up to `floorsPerCar`, else two.
[[nodiscard]] std::uint32_t CarsOf(std::uint32_t floors,
                                   const ElevatorRules& rules) noexcept;

// Minutes one car takes for a whole cycle, ground floor to the top and back.
[[nodiscard]] double CycleMinutes(std::uint32_t floors,
                                  const ElevatorRules& rules) noexcept;

// The first minute at or after `after` at which car `car`'s doors close at
// `floor`, going up or down. The top floor only has a way down and the
// ground floor only a way up. `floors` must be at least 2.
[[nodiscard]] double PassAt(std::uint32_t floors, std::uint32_t car,
                            std::uint32_t floor, bool goingUp, double after,
                            const ElevatorRules& rules) noexcept;

// The minute an Elevator step's doors close at its first floor: the step ends
// when the car reaches the last, after riding every floor between. A robot waits
// at the car's doors until then.
[[nodiscard]] double BoardingMinute(const RouteStep& step,
                                    const ElevatorRules& rules) noexcept;

// Where a car is at `time`, in floors above the ground floor (fractional while
// it moves): the sweep the bookings follow, for the view to draw.
[[nodiscard]] double CarFloorAt(std::uint32_t floors, std::uint32_t car, double time,
                                const ElevatorRules& rules) noexcept;

// What a booking gives: the car and its place, the minute the doors close at
// the floor the robot gets in at, and the minute the car arrives at the floor
// it gets out at.
struct ElevatorRide {
    std::uint32_t car{};
    std::uint32_t place{};
    double boardsAt{};
    double arrivesAt{};
};

class ElevatorBookings {
public:
    // The pass of any car, among each car's next six, that arrives first
    // (ties to car 0) and has a place free on every floor between `from` and
    // `to`. Marks the place. Nothing when the building has no car, `from` is
    // `to`, or all of those passes are full.
    [[nodiscard]] std::optional<ElevatorRide> Book(
        EntityId building, std::uint32_t floors, std::uint32_t from,
        std::uint32_t to, double readyAt, const ElevatorRules& rules);

    // Gives back the place an Elevator step holds. A step that holds none (a
    // pass that was never booked) is ignored.
    void Release(const RouteStep& step, std::uint32_t floors,
                 const ElevatorRules& rules);

    // Forgets everything, then books every Elevator step of every walking
    // robot's route. `city` gives each building's floor count.
    void Rebuild(const std::vector<Robot>& robots, const City& city,
                 const ElevatorRules& rules);

    // Drops the passes whose last booked ride arrived before `minute`. Book
    // reads only passes still to come, so this changes no booking; it frees
    // the passes Release could not find - booked before construction raised,
    // lowered or erased their building, which moves its passes' times.
    void Forget(double minute);

    [[nodiscard]] std::size_t PassesHeld() const noexcept {
        return passes_.size();
    }

private:
    // (building, car, cycle number, goes up): one pass of one car.
    using PassKey = std::tuple<std::uint64_t, std::uint32_t, std::int64_t, bool>;
    struct Pass {
        // Per floor interval (floor i to i + 1), a mask of the places taken.
        std::vector<std::uint64_t> masks;
        // The latest minute a ride booked on it arrives.
        double lastArrival{};
    };
    std::map<PassKey, Pass> passes_;

    void Mark(const PassKey& key, std::uint32_t from, std::uint32_t to,
              std::uint32_t floors, std::uint32_t place, double arrives);
};

}  // namespace mechapunk::sim
