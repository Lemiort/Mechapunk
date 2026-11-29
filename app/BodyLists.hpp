#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "SimulationHost.hpp"
#include "mechapunk/sim/Settings.hpp"

namespace mechapunk {

// One part of a robot's body as the robot page shows it.
struct BodyRow {
    std::string part;  // "head", "torso", "left hand", "right hand", "legs".
    std::int32_t condition{};
    bool lost{false};
    // What this hand holds, "" when nothing (and always for the other parts).
    std::string held;
};

// The five parts, head first. The first item held is in the dominant hand,
// the second in the other one (a lost hand holds nothing).
[[nodiscard]] std::vector<BodyRow> BodyRows(const RobotFrame& robot);

// What the body means for the robot, one sentence each, worst first:
// "walks 2.5 times slower", "one hand free", "a new torso would add life".
// Nothing is said of a body that is whole.
[[nodiscard]] std::vector<std::string> BodySentences(const RobotFrame& robot,
                                                     const sim::BodySettings& body);

}  // namespace mechapunk
