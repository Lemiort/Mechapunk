#include "RouteLists.hpp"

#include <cstddef>
#include <format>

#include "mechapunk/sim/City.hpp"

namespace mechapunk {

namespace {

std::string Minutes(double from, double to) {
    const double length = to - from;
    return length < 1.0 ? std::string{"under a minute"}
                        : std::format("{:.0f} min", length);
}

std::optional<std::uint32_t> StationOf(const sim::City& city, std::uint32_t platform) {
    if (platform >= city.guideway.platforms.size()) {
        return std::nullopt;
    }
    return city.guideway.platforms[platform].station;
}

}  // namespace

std::vector<RouteRow> RouteRows(const RobotFrame& robot, const sim::City& city, double now) {
    std::vector<RouteRow> rows;
    if (robot.route == nullptr) {
        return rows;
    }
    const std::vector<sim::RouteStep>& steps = *robot.route;
    const sim::RouteStep* current = sim::StepAt(steps, now);
    for (std::size_t index = 0; index < steps.size(); ++index) {
        const sim::RouteStep& step = steps[index];
        RouteRow row{.kind = step.kind,
                     .starts = step.starts,
                     .ends = step.ends,
                     .current = current == &step};
        const std::string span = Minutes(step.starts, step.ends);
        switch (step.kind) {
            case sim::StepKind::Indoors:
                row.building = step.building;
                row.room = step.room;
                row.text = step.room.IsValid() ? std::format("Through the room, {}", span)
                                               : std::format("Across the floor to the core, {}", span);
                break;
            case sim::StepKind::Stairs:
                row.building = step.building;
                row.text = std::format("Stairs, floor {} to {}, {}", step.fromFloor,
                                       step.toFloor, span);
                break;
            case sim::StepKind::Elevator:
                row.building = step.building;
                // Which car, and how long it takes, is known once it has come.
                // REQ-355
                row.text = step.boards > 0.0
                               ? std::format("Elevator {}, floor {} to {}, place {}, {}", step.car + 1,
                                             step.fromFloor, step.toFloor, step.place + 1, span)
                               : std::format("Elevator, floor {} to {}, {} at most", step.fromFloor, step.toFloor, span);
                break;
            case sim::StepKind::Street:
                row.text = std::format("Along the streets, {}", span);
                break;
            case sim::StepKind::StationStairs:
                row.station = StationOf(city, step.platform);
                row.text = std::format("Station stairs {}, {}", step.up ? "up" : "down", span);
                break;
            case sim::StepKind::Wait: {
                row.station = StationOf(city, step.platform);
                const bool left = index > 0 && steps[index - 1].kind == sim::StepKind::Wait &&
                                  steps[index - 1].platform == step.platform;
                row.text = left ? std::format("Left on the platform by a full train, waits {}", span)
                                : std::format("Waits on the platform, {}", span);
                if (index + 1 < steps.size() && steps[index + 1].kind == sim::StepKind::Ride) {
                    row.line = steps[index + 1].line;
                }
                break;
            }
            case sim::StepKind::Ride:
                row.line = step.line;
                row.text = std::format("Car {}, place {}, in by door {}, out by door {}, {}",
                                       step.car + 1, step.place + 1, step.door + 1,
                                       step.alightDoor + 1, span);
                break;
            case sim::StepKind::Alight:
                row.building = step.building;
                row.text = std::format("Off the train, car {}, seat {}, {}", step.car + 1, step.place + 1, span);
                break;
            case sim::StepKind::Transfer:
                row.line = step.line;
                row.text = std::format("Changes line, {}", span);
                break;
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

}  // namespace mechapunk
