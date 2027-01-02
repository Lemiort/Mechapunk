#pragma once

// What robots on shift are seen to do at their places. Pure.
// REQ-366

#include <cstdint>
#include <optional>

#include "RobotMotion.hpp"

namespace mechapunk {

// What a place in a room is before, for who works there.
enum class RobotTask : std::uint8_t { None, Machine, Bench, Counter, Bed, Desk };

// What a robot at its `task` does next, the `round`-th time it is free to; now
// and then it only rests. Always the same for the same robot and round.
[[nodiscard]] std::optional<RobotAct> NextWork(RobotTask task, std::uint64_t robot, std::uint64_t round);

// Whether it is one of those.
[[nodiscard]] constexpr bool IsWork(RobotAct act) {
    return act == RobotAct::Using || act == RobotAct::Reaching || act == RobotAct::Fixing || act == RobotAct::Typing;
}

// How long a movement takes that is made once, in seconds (clips.glb); 0 for
// those that go on and on.
[[nodiscard]] constexpr double GestureSeconds(RobotAct act) {
    switch (act) {
        case RobotAct::Talking:
        case RobotAct::TalkingSeated:
            return 5.87;
        case RobotAct::Agreeing:
        case RobotAct::Refusing:
        case RobotAct::Reaching:
            return 2.5;
        case RobotAct::Using:
            return 2.0;
        case RobotAct::Fixing:
            return 5.2;
        case RobotAct::Typing:
            return 5.0;
        default:
            return 0.0;
    }
}

}  // namespace mechapunk
