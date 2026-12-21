// REQ-080
// Reading a route: the minute its robot arrives, the step it is in at a
// given minute, and whether its steps join up. The simulation only ever
// books steps elsewhere; what lives here is the few questions any reader of a
// route has to ask it.
#include "mechapunk/sim/Route.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace mechapunk::sim {

namespace {

// A step's minutes come from scaled walking, riding and waiting times, so
// one that should end exactly on a whole minute lands a few multiples of ten
// to the ninth off it. One ten-billionth of a minute is far below anything
// the simulation can act on, so it is the slack the joins are checked with,
// and the amount dropped before an arrival is rounded up: a whole minute
// that crept over its tick by a rounding error costs the robot a minute it
// does not have to spend, while a step that really ends part way into a
// minute still costs the robot the rest of that minute.
constexpr double kMinuteSlack = 1e-9;

}  // anonymous namespace

[[nodiscard]] Tick ArrivalTick(const std::vector<RouteStep>& route) {
    if (route.empty()) {
        return 0;
    }
    return static_cast<Tick>(std::ceil(route.back().ends - kMinuteSlack));
}

[[nodiscard]] const RouteStep* StepAt(const std::vector<RouteStep>& route,
                                      double time) {
    for (const RouteStep& step : route) {
        // The step under way at `time`: a step that ended exactly at `time`
        // is over, so the robot has already moved on to the next one.
        if (time < step.ends) {
            return &step;
        }
    }
    // Past the end of the route, the robot stands on its last step; before
    // its start it is already shown on the first one.
    return route.empty() ? nullptr : &route.back();
}

[[nodiscard]] bool Continuous(const std::vector<RouteStep>& route) {
    for (std::size_t step = 1; step < route.size(); ++step) {
        if (std::abs(route[step].starts - route[step - 1].ends) >
            kMinuteSlack) {
            return false;
        }
    }
    return true;
}

// The metro part of a route: the ride steps it begins and ends with, and the
// two minutes from the boarding platform to the last arrival. A ride step says
// only which run of which line it takes and at which stops it gets on and off,
// which is what `RideSpan` passes on; the minutes are asked as the robot's own
// times, so a ride that had to wait for a full train is read as the longer one
// it really is. The first `Wait` step of the route marks the minute it stepped
// onto the platform, since that is when the robot stopped being one on foot.
[[nodiscard]] std::optional<RideSpan> RideOf(const std::vector<RouteStep>& route) {
    const RouteStep* first{};
    const RouteStep* last{};
    const RouteStep* waiting{};
    for (const RouteStep& step : route) {
        if (step.kind != StepKind::Ride) {
            if (step.kind == StepKind::Wait && !waiting) {
                waiting = &step;
            }
            continue;
        }
        if (!first) {
            first = &step;
        }
        last = &step;
    }
    if (!first) {
        return {};
    }
    return RideSpan{.line = first->line,
                    .run = first->run,
                    .fromStop = first->fromStop,
                    .alightLine = last->line,
                    .alightRun = last->run,
                    .toStop = last->toStop,
                    .boardsAt = waiting ? waiting->starts : first->starts,
                    .alightsAt = last->ends};
}

}  // namespace mechapunk::sim
