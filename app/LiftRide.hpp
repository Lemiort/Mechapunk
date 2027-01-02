#pragma once

// A robot's ride in a lift, minute by minute: it waits at the doors until the
// car it called has come, steps in while they stand open, and goes up or down
// with the car, stopping where the car stops.
// REQ-349, REQ-355

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <utility>
#include <vector>

#include "mechapunk/sim/Elevators.hpp"

namespace mechapunk {

// Every car of the city as one frame shows it.
struct LiftMotion {
    std::vector<sim::Lift> cars;  // Sorted by building and car.
    sim::ElevatorRules rules{};

    // One that never moved stands on the ground floor, its doors shut.
    [[nodiscard]] const sim::Lift& CarOf(sim::EntityId building, std::uint32_t car) const {
        static const sim::Lift kNeverMoved;
        const auto found = std::ranges::lower_bound(cars, std::pair{building.value, car}, {},
                                                    [](const sim::Lift& lift) { return std::pair{lift.building.value, lift.car}; });
        return found != cars.end() && found->building == building && found->car == car ? *found : kNeverMoved;
    }

    // Floors above the ground floor, fractional while it moves.
    [[nodiscard]] double FloorAt(sim::EntityId building, std::uint32_t car, double minute) const {
        return sim::CarFloorAt(CarOf(building, car), minute);
    }

    // How far its doors stand open on `floor`, 0 to 1: they open as it comes
    // to rest and close in the last moments before it leaves.
    [[nodiscard]] float DoorsOpen(sim::EntityId building, std::uint32_t car, std::uint32_t floor, double minute) const {
        constexpr double kSliding = 0.015;
        double open = 0.0;
        for (const sim::LiftLeg& leg : CarOf(building, car).legs) {
            if (leg.from == floor && leg.to == floor) {
                open = std::max(open, std::min(minute - leg.starts, leg.ends - minute) / kSliding);
            }
        }
        return static_cast<float>(std::min(1.0, open));
    }
};

// A robot's way to the doors. Which car comes is known from the minute it calls
// in: until then it walks to the first one's doors, and then over to its own.
struct LiftApproach {
    double told{};
    double there{};  // At the doors, where it calls.
    double settled{};  // Before its own car.
};

[[nodiscard]] inline LiftApproach LiftApproachOf(const sim::RouteStep& step, const sim::ElevatorRules& rules) {
    const double there = step.starts + sim::ReachMinutes(step, rules);
    LiftApproach way{.told = std::floor(there), .there = there, .settled = there};
    if (step.car != 0) {
        way.settled = std::max(there, way.told + 0.1);
        if (step.boards > 0.0) {
            way.settled = std::max(there, std::min(way.settled, std::midpoint(there, step.boards)));
        }
    }
    return way;
}

struct LiftRide {
    double opens{};  // When it steps in; before that it waits at the doors.
    float in{};  // From the doors, 0, to its place in the car, 1.
    double floor{};  // Floors above the ground, as the car's.
};

[[nodiscard]] inline LiftRide LiftRideAt(const sim::RouteStep& step, double minute, const LiftMotion& lifts) {
    constexpr double kBefore = 0.08;
    constexpr double kStepIn = 0.05;
    if (step.boards <= 0.0) {
        return {.opens = std::numeric_limits<double>::infinity(), .floor = static_cast<double>(step.fromFloor)};
    }
    // Not before it is at the doors.
    LiftRide ride{.opens = std::min(step.boards, std::max(step.boards - kBefore, LiftApproachOf(step, lifts.rules).settled))};
    const double takes = std::clamp(step.boards - ride.opens, 1e-6, kStepIn);
    ride.in = static_cast<float>(std::clamp((minute - ride.opens) / takes, 0.0, 1.0));
    const auto [low, high] = std::minmax(step.fromFloor, step.toFloor);
    ride.floor = minute < step.boards ? static_cast<double>(step.fromFloor)
                                      : std::clamp(lifts.FloorAt(step.building, step.car, minute), static_cast<double>(low), static_cast<double>(high));
    return ride;
}

// The minute until which one in this step stands waiting, for a lift or a
// train, as far as it is known; 0 if it does not wait.
// REQ-368
[[nodiscard]] inline double WaitsUntil(const sim::RouteStep& step, double minute, const LiftMotion& lifts) {
    const double until = step.kind == sim::StepKind::Elevator ? LiftRideAt(step, minute, lifts).opens
                         : step.kind == sim::StepKind::Wait   ? step.ends
                                                              : 0.0;
    return minute < until ? until : 0.0;
}

}  // namespace mechapunk
