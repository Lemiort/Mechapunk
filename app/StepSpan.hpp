#pragma once

// Which steps of a route are walked together. The simulation gives no time to
// some steps - through a shop's street door, up a station's stairs - and a step
// without time would be a leap.

#include <algorithm>
#include <cstddef>
#include <vector>

#include "mechapunk/sim/Route.hpp"

namespace mechapunk {

// Steps `first` to `last`, walked as one from `start` to `end`.
struct StepSpan {
    std::size_t first{};
    std::size_t last{};
    double start{};
    double end{};
};

// The steps walked together with `current`, the step under way. Steps without
// time go with the step on foot before them, else with the next one that has
// time. Those left at the end have until the robot arrives, at `arrives`.
// REQ-341
[[nodiscard]] inline StepSpan SpanOf(const std::vector<sim::RouteStep>& steps, std::size_t current, double arrives) {
    const auto timeless = [&](std::size_t step) { return steps[step].ends - steps[step].starts < 1e-6; };
    const auto onFoot = [&](std::size_t step) {
        using enum sim::StepKind;
        const sim::StepKind kind = steps[step].kind;
        return kind == Indoors || kind == Stairs || kind == Street || kind == StationStairs || kind == Transfer;
    };
    // Back to the first of the steps without time right before `step`.
    const auto runBefore = [&](std::size_t step) {
        while (step > 0 && timeless(step - 1)) {
            --step;
        }
        return step;
    };
    StepSpan span{.first = current, .last = current, .start = steps[current].starts, .end = steps[current].ends};
    if (timeless(current)) {
        // Only the last step is under way without time of its own.
        span.first = runBefore(current);
        if (span.first > 0 && onFoot(span.first - 1)) {
            --span.first;
            span.start = steps[span.first].starts;
        } else {
            span.end = std::max(span.end, arrives);
        }
        return span;
    }
    if (steps[current].kind == sim::StepKind::Ride || steps[current].kind == sim::StepKind::Alight) {
        return span;
    }
    if (const std::size_t run = runBefore(current); run == 0 || !onFoot(run - 1)) {
        span.first = run;
    }
    while (onFoot(current) && span.last + 1 < steps.size() && timeless(span.last + 1)) {
        ++span.last;
    }
    return span;
}

}  // namespace mechapunk
