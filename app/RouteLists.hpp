#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "SimulationHost.hpp"
#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Route.hpp"

namespace mechapunk {

// One step of a walking robot's saved route as the robot page lists it: what
// it is in words, when, and the things it names - for the page to draw as
// links. Plain data, no drawing (task O, step O11).
struct RouteRow {
    sim::StepKind kind{sim::StepKind::Indoors};
    std::string text;       // "Elevator 2 of the building, floor 14 to 0".
    double starts{};        // Game minutes, as in the step.
    double ends{};
    bool current{false};    // The step under way at `now`.
    sim::EntityId building;  // None when the step names no building.
    sim::EntityId room;      // None when it names no room.
    std::optional<std::uint32_t> line;     // The metro line it rides or waits for.
    std::optional<std::uint32_t> station;  // The station whose platform it uses.
};

// One row per step of the robot's route, in order, never skipping a step. A
// robot with no saved route has no rows. `city` gives the platform's station
// and the line a Wait step is waiting for.
[[nodiscard]] std::vector<RouteRow> RouteRows(const RobotFrame& robot, const sim::City& city,
                                              double now);

}  // namespace mechapunk
