#pragma once

// A robot's ride in a lift, minute by minute: it waits at the doors, steps in
// while they stand open, and goes up or down with the car, stopping where the
// car stops.
// REQ-349

#include <algorithm>
#include <cmath>

#include "mechapunk/sim/Elevators.hpp"

namespace mechapunk {

struct LiftRide {
    double opens{};  // When it steps in; before that it waits at the doors.
    float in{};  // From the doors, 0, to its place in the car, 1.
    double floor{};  // Floors above the ground, as the car's.
};

[[nodiscard]] inline LiftRide LiftRideAt(const sim::RouteStep& step, double minute, const sim::ElevatorRules& rules) {
    constexpr double kBefore = 0.08;
    constexpr double kStepIn = 0.05;
    const double boards = std::clamp(sim::BoardingMinute(step, rules), step.starts, step.ends);
    // Whoever comes as the doors close hurries: first to them, then in.
    LiftRide ride{.opens = std::max(boards - kBefore, step.starts + (0.6 * (boards - step.starts)))};
    const double takes = std::clamp(boards - ride.opens, 1e-6, kStepIn);
    ride.in = static_cast<float>(std::clamp((minute - ride.opens) / takes, 0.0, 1.0));
    const double move = 1.0 / std::max(1U, rules.floorsPerMinute);
    const double leg = move + (rules.stopSeconds / 60.0);
    const double since = std::max(0.0, minute - boards);
    const double passed = std::floor(since / leg);
    const double gone = passed + std::min(1.0, (since - (passed * leg)) / move);
    const double from = step.fromFloor;
    const double to = step.toFloor;
    ride.floor = from < to ? std::min(to, from + gone) : std::max(to, from - gone);
    return ride;
}

// How far a lift's doors stand open on `floor`, 0 to 1: they close in the last
// moments before the car leaves and open as it comes to rest.
[[nodiscard]] inline float LiftDoorsOpen(std::uint32_t floors, std::uint32_t car, std::uint32_t floor, double minute,
                                         const sim::ElevatorRules& rules) {
    constexpr double kMoving = 0.015;
    const auto away = [&](double at) { return std::abs(sim::CarFloorAt(floors, car, at, rules) - floor); };
    const double whole = kMoving * std::max(1U, rules.floorsPerMinute);
    const double shut = std::max(away(minute - kMoving), away(minute + kMoving)) / whole;
    return away(minute) > 1e-6 ? 0.0F : static_cast<float>(1.0 - std::min(1.0, shut));
}

}  // namespace mechapunk
