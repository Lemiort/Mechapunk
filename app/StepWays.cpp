// REQ-363
// See StepWays.hpp.

#include "StepWays.hpp"

#include <algorithm>
#include <utility>

namespace mechapunk {

const KeptWay* StepWays::Find(sim::EntityId robot, const std::vector<sim::RouteStep>& route, std::size_t step, sim::Tick departs,
                              sim::Tick arrives) const {
    const auto found = ways_.find(robot.value);
    if (found == ways_.end()) {
        return nullptr;
    }
    const KeptWay& way = found->second;
    return way.step == step && way.departs == departs && way.arrives == arrives && way.route == route ? &way : nullptr;
}

void StepWays::Keep(sim::EntityId robot, KeptWay way) {
    ways_.insert_or_assign(robot.value, std::move(way));
}

void StepWays::Drop(sim::EntityId building) {
    std::erase_if(ways_, [&](const auto& entry) { return std::ranges::contains(entry.second.buildings, building); });
}

}  // namespace mechapunk
